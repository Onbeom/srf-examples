English · [한국어](README_KO.md)

# service-events

Who may see what a service was asked? Every service and action in this repository is in `configs/services.json`: `shown` (its request and answer may appear on `<service>/_service_event`) or `withheld` (only who called and when: passwords, keys, typed text). When you add, move or remove a service, add its line there.

```bash
python3 tests/service-events/tests/check.py          # fails when the list and the code differ
python3 tests/service-events/tests/check.py --list   # what is in no list yet
```
