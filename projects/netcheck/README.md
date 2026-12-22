# Network checker

Runs the first checks a support technician would, then says what is most likely wrong.

```bash
make
./netcheck
./netcheck www.sasktel.com
```

## How it works

1. Connects to 1.1.1.1 by number. This works even if DNS is broken.
2. Looks up the website's name, which tests DNS.
3. Connects to the website on port 443.
4. Checks that at least 10% of the disk is free.

The pattern of passes and failures decides the advice. For example, if step 1 passes and step 2 fails, the problem is DNS.

Connections use a non-blocking socket and `poll()`, so each address gets at most 3 seconds.

## Limits

It checks that a website accepts connections, not that its pages load correctly. The DNS lookup uses the system's own time limit. It runs on macOS and Linux, not Windows.
