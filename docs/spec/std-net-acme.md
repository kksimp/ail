# Standard library: `std.net.acme`

Chapter key: `acme`

> **Status:** Drafted. Implemented in AIL (`std/net/acme.ail`, ADR 1539) over
> `std.net`, `std.crypto` and `std.hash`. Tested offline
> (`tests/cases/std_net_acme.ail`) and against Pebble (`tools/acme-interop/run.sh`).
> **Unaudited:** the signing, request and certificate code is in-house and has
> had no outside review.

An ACME client (RFC 8555): it gets TLS certificates from Let's Encrypt, ZeroSSL
or any ACME server, proving control of each name with the HTTP-01, DNS-01 or
TLS-ALPN-01 challenge (RFC 8737), and asks the server when to renew (ACME
Renewal Information, RFC 9773). Keys are P-256 and requests are signed with
ES256. `use std.net.acme` is always written; the module is used as `acme`.

The module keeps no files and starts no servers. The program stores the account
key, the certificate keys and the chains, and puts each challenge answer in
place through a `Solver`.

```ail norun rules=acme.2,acme.5,acme.9
use std.net.acme
use std.fs

fn write_file(p acme.Pending) ! Fail
    fs.write_text("/srv/www/.well-known/acme-challenge/{p.token}", p.key_authorization) else err
        return Fail(msg: "{err}")

fn remove_file(p acme.Pending)
    fs.remove("/srv/www/.well-known/acme-challenge/{p.token}") else return

fn main() !
    key := acme.key_from_pem(fs.read_text("account.key")?)?
    mut c := acme.connect(acme.LETS_ENCRYPT_STAGING, key, acme.options())?
    c.register(["mailto:ops@example.com"], true)?
    solver := acme.Solver(kind: "http-01", present: write_file, cleanup: remove_file)
    got := c.obtain(["example.com", "www.example.com"], solver, "")?
    fs.write_text("example.com.pem", got.chain)?
    fs.write_text("example.com.key", "")?
    fs.set_mode("example.com.key", 384)?           # the owner only (0600)
    fs.write_text("example.com.key", acme.key_pem(got.key)?)?
```

## The client

**acme.1** — `std.net.acme` provides the client (`connect`, `Client` and its
methods), the challenge answers (`Pending`, `Solver`, `alpn_certificate`),
keys and requests (`new_key`, `thumbprint`, `key_pem`, `key_from_pem`, `csr`),
certificates (`pem`, `pem_blocks`, `cert_info`, `cert_info_der`), renewal
(`cert_id`, `renew_at`, `Client.renewal_window`) and the errors (`AcmeError`,
`AcmeKind`). The constants `LETS_ENCRYPT`, `LETS_ENCRYPT_STAGING` and `ZEROSSL`
are directory URLs; `ALPN_PROTOCOL` is `acme-tls/1`. *(ADR 1539)*

**acme.2** — `connect(url str, key bytes, o Options) Client ! AcmeError` reads
the directory at `url` and returns a client for the account key `key`. It sends
nothing signed. `c.directory` holds the URLs and `meta` fields
(`terms`, `eab_required`, `profiles`); `c.account` is the account URL, `""`
until `register` or `find_account`. Details: [below](#more-on-acme2). *(ADR 1539)*

**acme.3** — `options() Options` is 30-second requests (`timeout_ms`), two
minutes of polling (`wait_ms`) at two-second intervals (`poll_ms`) and the
server's default certificate profile (`profile` `""`). `c.options` may be
changed at any time. *(ADR 1539)*

**acme.4** — Keys are 32-byte P-256 secrets (`std.crypto.7`). `new_key()` makes
one (effect `random`). `thumbprint(key) str` is the RFC 7638 thumbprint of its
public key, base64url. `key_pem(key) str ! AcmeError` writes it as a SEC 1
`EC PRIVATE KEY` PEM block, the form `net.serve_tls` loads; `key_from_pem(text)
bytes ! AcmeError` reads that form or an unencrypted PKCS #8 `PRIVATE KEY`
block. A key that is not 32 bytes, is zero or not below the curve's order, or a
PEM text with no P-256 key (a key that names another curve is not one), fails
with `BadArgument`. A key file is a secret: create it empty, restrict it with
`fs.set_mode(path, 384)` and then write it, as the example above does.
*(ADR 1539)*

```ail tool=run,FILE expect=true rules=acme.4
use std.net.acme

fn main() !
    key := acme.new_key()
    back := acme.key_from_pem(acme.key_pem(key)?)?
    print(back == key and acme.thumbprint(key).len() == 43)
```

**acme.5** — `c.register(contacts List[str], agree bool) str ! AcmeError`
creates the account for the client's key, or finds the one it has, and sets and
returns `c.account`. `agree` accepts the terms of service. `c.register_eab(contacts,
agree, kid, hmac_key)` adds external account binding (RFC 8555 section 7.3.4)
for CAs that need it, such as ZeroSSL; `hmac_key` is base64url.
`c.find_account() str ! AcmeError` finds the account without creating one and
fails with `Unauthorized` when there is none. `c.update_contacts(contacts)`
replaces the contacts. *(ADR 1539)*

**acme.6** — `c.new_order(names List[str], replaces str) Order ! AcmeError`
orders a certificate for DNS names (`*.` for a wildcard) and IPv4 addresses
(RFC 8738); `replaces` is the `cert_id` of the certificate it renews, or `""`
(RFC 9773 section 5). `c.order(url)` reads an order again. Names are sent in
lowercase. No names, or a name with a space, `/` or `:`, fails with
`BadArgument`; IPv6 identifiers are not supported. *(ADR 1539)*

**acme.7** — `c.authorization(url) Authorization ! AcmeError` reads one of an
order's `authorizations`, with its `challenges`; an authorization with a
challenge token that is not base64url (RFC 8555 section 8.3) fails with
`Protocol`, since a solver names files and records by it. `c.respond(ch)` tells the
server a challenge's answer is in place; `c.wait_authorization(url)` polls until
it is `Valid` (returned) or not `Pending` any more (`Invalid`, with the failed
challenge's detail), at most `Options.wait_ms` (`Timeout`). `c.deactivate(url)`
gives an authorization up. Polls wait for the server's `Retry-After`, at most
60 seconds, or `Options.poll_ms`. *(ADR 1539)*

**acme.8** — `c.pending(domain, ch) Pending ! AcmeError` is what a solver must
put in place for challenge `ch`. Details: [below](#more-on-acme8). *(ADR 1539)*

**acme.9** — `c.obtain(names, solver Solver, replaces str) Issued ! AcmeError`
gets a certificate in one call. Details: [below](#more-on-acme9). *(ADR 1539)*

**acme.10** — `csr(key bytes, names List[str]) bytes ! AcmeError` is a PKCS #10
certificate request (RFC 2986), DER, signed with ECDSA SHA-256: the names in
subjectAltName, the first also as the common name when it has at most 64
characters. ECDSA nonces are derived (RFC 6979), so the same key and names give
the same bytes. `c.finalize(o, csr_der) Order ! AcmeError` sends it for a
`Ready` order and polls until the order is `Valid` (returned, with its
`certificate` URL) or failed; `c.wait_order(url)` is that poll alone.
`c.download(url) str ! AcmeError` is the chain as PEM, the leaf first. *(ADR 1539)*

**acme.11** — `c.revoke(cert_der bytes, reason int) ! AcmeError` revokes a
certificate the account holds; `reason` is an RFC 5280 reason code (0
unspecified, 1 key compromise, 4 superseded, 5 cessation of operation). *(ADR 1539)*

## Certificates and renewal

**acme.12** — `pem(label, der) str` writes a PEM block (RFC 7468, lines of 64);
`pem_blocks(text, label) List[bytes]` reads every block with that label, in
order, skipping ones that are not base64. `cert_info(chain str) CertInfo !
AcmeError` reads the first certificate of a PEM chain, `cert_info_der(der)` one
DER certificate: `not_before` and `not_after` (Unix seconds), `names` (the
subjectAltName DNS names and IPv4 addresses, in order), `serial` (the serial
number's DER content bytes), `issuer_key_id` (the authority key identifier,
empty when absent) and `der`. A text with no certificate, or DER that does not
parse, fails with `BadCert`. Nothing here checks a signature or a chain. *(ADR 1539)*

```ail tool=run,FILE expect=BadCert rules=acme.12
use std.net.acme

fn main()
    if info := acme.cert_info("no certificate here")
        print(info.names)
    else err
        print(err.kind.name())
```

**acme.13** — `cert_id(info) str ! AcmeError` is the certificate's ARI id
(RFC 9773 section 4.1): base64url of `issuer_key_id`, a dot, base64url of
`serial`; a certificate with no authority key identifier fails with `BadCert`.
`c.renewal_window(info) Window? ! AcmeError` asks the server when to renew:
`start` and `end` in Unix seconds, `explanation` (a URL or `""`) and
`retry_after` (seconds until asking again; 21600 when the server says nothing),
or `none` when the server has no renewal information. `renew_at(info) int` is
the fallback: the second at which a third of the certificate's lifetime is
left. *(ADR 1539)*

**acme.14** — Every failure is an `AcmeError` with `kind`, `problem` (the
RFC 8555 error type, such as `urn:ietf:params:acme:error:rateLimited`, or
`""`), `status` (the HTTP status, 0 when none), `retry_after` (seconds from
`Retry-After`, 0 when none) and `message`. Details: [below](#more-on-acme14). *(ADR 1539)*

**acme.15** — A local certificate authority, for development and private
networks: `local_ca(key, name, now, days) bytes ! AcmeError` is a self-signed
root certificate (DER) with common name `name`, valid from `now` (Unix seconds)
for `days`, marked as a CA that signs only end certificates (basic constraints
with path length 0, key usage certificate and CRL signing).
`local_cert(ca_key, ca_name, key, names, now, days) bytes ! AcmeError` is a
server certificate (DER) for `names` (DNS names or IPv4 addresses) with the
public key of `key`, signed by `ca_key` and naming `ca_name` as its issuer, for
server authentication only. An empty `names`, a non-positive `days` or a bad
key fails with `BadArgument`. Clients trust these certificates only once the
root is added to their trust store. *(ADR 1539 and its 2026-12-22 amendment)*

```ail tool=run,FILE expect=true rules=acme.15
use std.net.acme

fn main() !
    ca_key := acme.new_key()
    ca := acme.local_ca(ca_key, "Example Local CA", 1764800000, 3650)?
    leaf := acme.local_cert(ca_key, "Example Local CA", acme.new_key(), ["app.localhost"], 1764800000, 7)?
    print(acme.cert_info_der(leaf)?.names == ["app.localhost"] and ca.len() > 0)
```

## Rejected alternatives

- **Storage, locks and a renewal loop in the module.** Where certificates live
  (files, a cluster store, a key-value service), how nodes share them and when
  a server reloads them belong to the program. The module gives the protocol
  and the facts (`cert_info`, `renewal_window`, `renew_at`) a loop needs.
- **A built-in HTTP-01 server.** A web server already listens on port 80; a
  second listener would fight it for the port. The `Solver` lets the program
  answer from the server it runs.
- **RSA keys.** P-256 is shorter, faster to sign and accepted by every public
  ACME CA. RSA account and certificate keys can be added with a key type
  without changing the calls.
- **A `Solver` trait.** Two function fields are enough to carry the program's
  state through closures over a `ref`, and need no `impl` for a one-off.
- **Errors as text.** An enum `kind` lets a renewal loop tell a rate limit
  (wait `retry_after`) from a refused challenge (alert someone) from a network
  failure (retry soon) without matching strings.

### `acme` reference

Details moved out of the numbered rules above, so `ail explain` stays short.

#### More on acme.2

A directory that is not JSON, answers other than 200, or lacks `newNonce`,
`newAccount` or `newOrder` fails with `Protocol`. `https` URLs follow
`std.net.5`: a test server with a private CA is reached by naming the CA file
in `SSL_CERT_FILE`. Every signed request is a JWS (RFC 7515) with `ES256`, the
account's `kid` once there is one and the key's `jwk` before, a fresh nonce
from the last answer's `Replay-Nonce` (or `newNonce`) and the request `url`;
reads are POST-as-GET with an empty payload. An answer of `badNonce` is retried
with the nonce it carries, up to three times, then fails with `BadNonce`.

#### More on acme.8

`key_authorization` is `TOKEN.THUMBPRINT` (RFC 8555 section 8.1). For HTTP-01
the server fetches `http_path` (`/.well-known/acme-challenge/TOKEN`) on port 80
and expects `key_authorization` as the body. For DNS-01 the TXT record
`dns_name` (`_acme-challenge.DOMAIN`, with no `*.`) must hold `dns_value`,
base64url of SHA-256 of `key_authorization`. For TLS-ALPN-01, `alpn_cert` is a
self-signed certificate (DER) for `domain` with the critical acmeIdentifier
extension holding SHA-256 of `key_authorization`, valid from a day before to a
week after the call, under the fresh key `alpn_key`; the server connects on
port 443 offering ALPN `acme-tls/1` and SNI `domain` and expects exactly that
certificate. `alpn_certificate(domain, key_authorization, key) bytes !
AcmeError` makes the same certificate for a given key. `std.net`'s TLS server
does not yet serve a certificate with a critical extension it doesn't know, so
a program answers TLS-ALPN-01 another way until it does.

#### More on acme.9

`obtain` makes a new order; for each authorization that is `Pending` it picks
the challenge of `solver.kind` (none offered fails with `Solver`), calls
`solver.present(pending)` (a `Fail` there fails with `Solver`), responds, waits
for the authorization, and calls `solver.cleanup(pending)` whatever happened;
authorizations already `Valid` are skipped. It then waits for the order to be
`Ready`, makes a fresh certificate key, sends `csr(key, names)`, waits, and
downloads. `Issued` holds `chain` (PEM), `key` (the certificate's secret),
`info` (`cert_info` of the chain) and the final `order`. One failure ends the
call; nothing is retried.

#### More on acme.14

`kind` is `BadArgument` (refused before sending), `Net` (no answer), `Protocol`
(an answer RFC 8555 doesn't allow), `BadNonce`, `RateLimited`, `Unauthorized`
(`unauthorized` or `accountDoesNotExist`), `Rejected` (any other problem
document), `Invalid` (a challenge, authorization or order became invalid),
`Timeout`, `Solver` or `BadCert`. A problem's `message` is its `detail` with the
status and short type.
