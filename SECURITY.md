# Security

## Where to get packages

Only install packages from https://edu.pingshengwu.com/synwav/ or from this repository's releases. Each release lists the SHA-256 of its `.fwsc` file. If you got a package elsewhere, compare it first:

```sh
shasum -a 256 synwav-0.23.fwsc
```

## What the link protects

Nothing. The units talk over open radio with no password and no encryption, so anyone in range can receive the packets and could send some of their own. Packets carry only the game. A unit drops packets with the wrong length, version or range of values, but this has not been tested against a deliberate attack.

## What a wireless install protects

An FM-1 takes firmware over the air only after its owner chose TAKE BY AIR and pressed PLAY, and gives it only after PLAY on that one too. Both screens show the same four-digit number, so you can tell that the two units are talking to each other. The transfer itself is open: anyone in range can receive it.

What came is installed only if it carries the author's Ed25519 signature over its identity and its contents. The public key is in `app/sign_key.h`. The signature does not stop an older signed version from being offered: read the version on the screen before you accept it.

The cable has no signature check, like the install page: whoever holds the FM-1 decides.

## Reporting a problem

Please use "Report a vulnerability" on this repository's Security tab, not a public issue. Say which version you run and how to repeat it.
