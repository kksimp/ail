# ail-starter

A starting point for a program in [AIL](https://github.com/kksimp/ail): a small command-line tool, its tests, and
a GitHub workflow that runs them on Linux, macOS and Windows.

1. Press **Use this template** on GitHub, then clone your new repository.
2. [Install AIL](https://github.com/kksimp/ail#install).
3. Run it:

```sh
ail run . README.md           # count the lines and words of this file
ail run . --words README.md   # only the words
ail test                      # the tests
ail build .                   # make a program you can copy
```

## Make it yours

- `main.ail` is the program: `main` reads the arguments and `count` does the work. Change `count`, and change its
  `@test` with it.
- `ail.pkg` names the package and lists in `caps` what `ail run` lets it reach.
- `.github/workflows/test.yml` picks the AIL release to test with.

## Other shapes

`ail new --web NAME` starts a web service and `ail new --app NAME` a windowed app.

## Licence

0BSD: copy this template and make it yours, with nothing to keep or credit. AIL itself has its own licence.
