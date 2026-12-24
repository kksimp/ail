# x509 test data

The three `*.key.pem` files (`leaf`, `localhost_leaf`, `rsa_leaf`) are throwaway test keys.
`gencerts.py` in this directory writes them, with the certificates, for the certificate
verifier tests (ADR 0368). They protect nothing.

The `rsa_bad_*.key.pem` files are `rsa_leaf`'s key with one number changed (`p = 0`, a wrong `p`,
a 12,000-bit `p`, a wrong `dp`, a wrong `e`), which the TLS server must refuse to load (std.net.46).
