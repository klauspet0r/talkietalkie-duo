# Security

Please report security problems privately through [GitHub's private report form](https://github.com/klauspet0r/talkietalkie-duo/security/advisories/new), not in a public issue.

Known limits, by choice:

- Someone holding a box can read its Wi-Fi passwords and pairing secret from flash. Flash encryption would permanently change the user's chip.
- The phone hotspot for changing Wi-Fi is open. It starts only by key and closes after 5 minutes.
- A message broker sees IP address, time and size of messages, and someone who learns the topic could disturb delivery. They cannot read or fake messages.
