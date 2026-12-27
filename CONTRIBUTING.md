# Contributing

Thanks for helping. The working rules are short and apply to people and AI agents alike: **[AGENTS.md](AGENTS.md)**.

In one line: one issue, one branch `feat/<number>-short-name`, one PR to `dev`.

## Build the firmware

Install [ESP-IDF 5.5.3](https://docs.espressif.com/projects/esp-idf/en/v5.5.3/esp32s3/get-started/index.html), then:

```bash
cd firmware
idf.py set-target esp32s3
idf.py build
idf.py -p <PORT> flash monitor
```

If the board does not respond: hold **BOOT**, press **RESET**, release **BOOT**, flash again.

## Run tests without a board

On Debian 13, install the compiler and mbedTLS 3 once with `sudo apt install gcc libc6-dev libmbedtls-dev`. From the repository root, run

```sh
sh firmware/host_tests/run.sh
```

Each `firmware/components/*/host_test/test_*.c` builds as a separate program. Give it its own `main` and include the implementation it tests.

## Report a problem

Use the bug form. Remove Wi-Fi names and passwords from logs first. Security problems go through [SECURITY.md](SECURITY.md), not a public issue.

Contributions are licensed under [GPLv3](LICENSE).
