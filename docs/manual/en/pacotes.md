# Using and publishing packages

<!-- arte: pacotes 6 -->

`mindstone pkg` installs StoneScript and Lua libraries.

```sh
mindstone pkg search            # lists the packages
mindstone pkg install caixa     # installs caixa and what it uses
mindstone pkg list
```

```stonescript trecho
var caixa = import caixa
>`2,1,@caixa.Topo(20)@
>`2,2,@caixa.Meio("Score: 10", 20)@
>`2,3,@caixa.Base(20)@
```

Packages go to `packages/`, in the current folder. The `packages.cfg` file keeps
what the project uses: whoever downloads the project runs `mindstone pkg install`
and gets the same packages. With `-g`, the package is valid for every project.

## Packages in the index

| Package | What for |
|---|---|
| `texto` | repeat, pad and center text |
| `caixa` | text frames |
| `json` | convert values to JSON (Lua) |
| [`markdown`](markdown.md) | show Markdown with `ui` |

The names of their functions are in Portuguese.

## Publishing

1. Create `registry/name/1.0.0/` with a `main.ss` (or an `init.lua`, for Lua).
2. Add a section to `registry/index.txt`:

```texto
[name 1.0.0]
description = What the package does, on one line
license = MIT
author = your name
depends = texto
file = main.ss name/1.0.0/main.ss SHA256_OF_THE_FILE
```

3. Open a pull request. The CI installs every package and checks the hashes.

The SHA-256 comes from `sha256sum main.ss`. **A published version does not
change**: to fix something, create a new version.

A package can also live in your own repository, with the index pointing to a ZIP.
The full format is in
[registry/README.md](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/registry/README.md).

## Security

The index and the downloads use `https`, and each file is checked against its
SHA-256 before it is installed. This guarantees that the file is the one in the
index, not that the code is good: read what you install.
