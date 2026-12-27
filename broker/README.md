# Run your own broker

Long Distance uses a free public broker. It may forget messages, and it can disappear. With your own, only you decide. You need a Raspberry Pi or any computer that is always on, with [Docker](https://docs.docker.com/engine/install/).

## 1. Start it

Copy this folder to that computer. In it, choose a password and start:

```bash
docker compose run --rm mosquitto mosquitto_passwd -c /mosquitto/data/passwords talkie
docker compose up -d
```

It starts again by itself after a power cut and keeps messages for a box that is off. The line `Read-only file system` is harmless.

## 2. Make it reachable from the other home

| Way | Effort | Good to know |
|---|---|---|
| **Small rented server** | Easiest | It already has a public address. Use the address from step 3 with TLS |
| **Port forwarding at home** | Medium | Forward TCP port 8883 in your router and use a dynamic DNS name. Many providers no longer give homes their own IPv4 address; then this cannot work |
| **VPN between both homes** | Most work | The boxes cannot join a VPN themselves, so both routers have to do it. Nothing is open to the internet |

Both boxes in the same home do not need a broker at all.

## 3. Protect the login with TLS

Messages are encrypted by the boxes, with or without TLS. But without it, your broker's user and password travel in plain text, and whoever reads them can use or disturb your broker. **Do not open port 1883 to the internet.**

You need a domain name that points to your broker, and a certificate that browsers accept, for example from [Let's Encrypt](https://certbot.eff.org/). The boxes refuse self-made certificates. Copy `fullchain.pem` and `privkey.pem` into a folder `certs` here, then add to `mosquitto.conf`:

```text
listener 8883
certfile /mosquitto/certs/fullchain.pem
keyfile /mosquitto/certs/privkey.pem
```

and to `docker-compose.yml`, replacing the port:

```yaml
    ports:
      - "8883:8883"
    volumes:
      - ./certs:/mosquitto/certs
```

Keep the volumes that are already there. Certificates expire: copy the new files and run `docker compose restart` after every renewal.

## 4. Tell the boxes

In the setup page choose **Long Distance**, open **Use your own message broker** and enter:

- Address: `mqtts://your-domain.example:8883`, or `mqtt://192.168.1.20:1883` for a test at home
- User `talkie` and your password

Do this for both boxes.
