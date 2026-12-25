"""Run with paho-mqtt 2.1.0 and a private state directory as the sole argument.
Repeat after 1, 24 and 72 hours. Each invocation checks only due sessions.
"""

import hashlib
import json
import secrets
import sys
import time
from contextlib import contextmanager
from pathlib import Path

import paho.mqtt.client as mqtt


def wait(client, ready):
    deadline = time.monotonic() + 30
    while not ready():
        if time.monotonic() > deadline:
            raise TimeoutError("MQTT response timed out")
        rc = client.loop(timeout=0.5)
        if rc:
            raise ConnectionError(mqtt.error_string(rc))


@contextmanager
def connection(host, client_id, clean=False):
    client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id,
                         clean_session=clean, protocol=mqtt.MQTTv311)
    client.tls_set()
    connected = []
    client.on_connect = lambda c, u, flags, rc, p: connected.append((flags, rc))
    client.connect(host, 8883)
    try:
        wait(client, lambda: connected)
        flags, rc = connected[0]
        if rc.is_failure:
            raise ConnectionError(str(rc))
        yield client, flags.session_present
    finally:
        client.disconnect()


def publish(host, receiver, topic):
    granted = []
    with connection(host, receiver) as (client, _):
        client.on_subscribe = lambda c, u, mid, codes, p: granted.extend(codes)
        client.subscribe(topic, qos=1)
        wait(client, lambda: granted)
        if granted[0] != 1:
            raise RuntimeError("QoS 1 subscription refused")

    payload = secrets.token_bytes(480_000)
    with connection(host, secrets.token_hex(11), clean=True) as (sender, _):
        info = sender.publish(topic, payload, qos=1, retain=False)
        wait(sender, info.is_published)
    return hashlib.sha256(payload).hexdigest()


def receive(host, receiver, topic, digest):
    messages = []
    with connection(host, receiver) as (client, present):
        if not present:
            return "session missing"
        client.on_message = lambda c, u, msg: messages.append(msg)
        try:
            wait(client, lambda: messages)
        except TimeoutError:
            return "no message in 30 s"
        msg = messages[0]
        if (msg.topic == topic and msg.qos == 1 and not msg.retain
                and len(msg.payload) == 480_000
                and hashlib.sha256(msg.payload).hexdigest() == digest):
            return "delivered"
        return "unexpected message"


def measure(folder, host, hours):
    path = folder / f"{host}-{hours}h.json"
    state = json.loads(path.read_text()) if path.exists() else {}

    def save():
        temp = path.with_suffix(".tmp")
        temp.write_text(json.dumps(state, indent=2))
        temp.replace(path)

    if not state:
        state.update(receiver=secrets.token_hex(11), topic=secrets.token_hex(32))
        save()
    receiver = state["receiver"]
    if "published" not in state:
        digest = publish(host, receiver, state["topic"])
        state.update(digest=digest, published=time.time())
        save()
    if time.time() < state["published"] + hours * 3600:
        return
    if "result" not in state:
        checked = time.time()
        result = receive(host, receiver, state["topic"], state["digest"])
        state.update(result=result, checked=checked)
        save()
    if "cleaned" not in state:
        with connection(host, receiver, clean=True):
            state.update(cleaned=time.time())
            save()


if __name__ == "__main__":
    directory = Path(sys.argv[1])
    directory.mkdir(parents=True, exist_ok=True)
    failed = False
    for hours in (1, 24, 72):
        for host in ("broker.hivemq.com", "broker.emqx.io"):
            try:
                measure(directory, host, hours)
            except Exception as error:
                failed = True
                with (directory / "errors.log").open("a") as log:
                    print(time.time(), host, hours, error, file=log)
                print(host, hours, error)
    sys.exit(int(failed))
