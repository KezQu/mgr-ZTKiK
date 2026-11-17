# Ascon-Hash256 (NIST SP 800-232)

Reference implementation by the Ascon designers, copied without modification from
<https://github.com/ascon/ascon-c> (commit `446347f21b209f3921c65ece70027c366cbe1693`,
directory `crypto_hash/asconhash256/opt64`, plus `tests/crypto_hash.h`).
License: CC0 1.0 (see `LICENSE`).

Verified against all 1025 vectors of `LWC_HASH_KAT_128_256.txt` from the same commit.
