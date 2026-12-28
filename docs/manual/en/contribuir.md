# Contributing

<!-- arte: contribuir 7 -->

Bug reports, fixes to the manual, packages and code are welcome at
[github.com/AlerrandroV/Stone-Script-Interpreter](https://github.com/AlerrandroV/Stone-Script-Interpreter).

## Setting up

On Linux, install the headers for the window first:

```sh
sudo apt install cmake g++ libreadline-dev \
  libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev \
  libxi-dev libxss-dev libxtst-dev libxkbcommon-dev libwayland-dev \
  wayland-protocols libegl1-mesa-dev libgles2-mesa-dev libdrm-dev \
  libgbm-dev libudev-dev libdbus-1-dev libdecor-0-dev
```

```sh
cmake -S . -B build
cmake --build build -j
ctest --test-dir build --output-on-failure
```

Without the window, `-DMINDSTONE_WINDOW=OFF` does without the headers.

## Tests

Each `tests/test_*.cpp` is a simple program with `CHECK` and `CHECK_EQ`. The CI
runs them all on Linux, macOS and Windows, with sanitizers and on other
architectures.

A bug that is fixed gets a test that failed before the fix.

Before you send a change, run `tools/check.sh`: it builds, runs the tests, looks
for defects in the C++ with `clang-tidy` 18 and, if there is an Android SDK,
checks the app. For a single part, use `tools/check.sh core`, `tidy` or `android`.

## The manual changes together with the code

The pages are in `docs/manual/`. Every change in the code that alters what the
user sees updates the manual **in the same commit**. The `docs` test helps, and
fails when:

- a native function, a component or an option is not in the manual;
- a link or an anchor does not exist;
- an example does not compile, or a `rodar` example gives an error;
- a page is not in the summary (`docs/manual/README.md`);
- a translation does not have the same pages, or a page does not have the same
  headings, examples, tables and links.

The `site_*` tests open every page in the site, in every language, on a wide
screen and on a phone's, and run the animations.

### Writing a page

It is ordinary Markdown, which can also be read on GitHub. The site understands
three more things:

| In the file | In the site |
|---|---|
| ` ```stonescript rodar 40x8 ` | the example runs right below, in 40 columns by 8 lines |
| `<!-- arte: name 7 -->` | the animation `site/arte/name.ss`, with 7 lines |
| `<!-- jogo: snake 40x20 -->` | the game `examples/snake.ss` |

A piece of code that does not run on its own, because it imports a file the
reader does not have, uses ` ```stonescript trecho `. Its syntax is still
checked.

### Translations

The manual is written in Portuguese, in `docs/manual/`, and translated in the
folders `en`, `es` and `ru`, with the same file names. A change in one page is
made in all four. The texts of the site itself, and the words inside the
animations, are in `site/textos.ss`.

The code of the examples is translated too, except for what is typed as it is:
`rodar`, `trecho`, and the names of functions and files.

### Seeing the site

```sh
cd site
mindstone pkg --index ../registry/index.txt install
mindstone --window -I ../docs -I ../examples main.ss
```

The site is published by itself at each push to `main`.

## Publishing a version

Change the number in `project(mindstone VERSION …)`, in `CMakeLists.txt`, and in
the two files it names. When the change reaches `main` and every test passes, the
`release.yml` workflow creates the tag and the
[Release](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases) by itself,
with the binaries, the signed APK and the web page.

To check first, without publishing anything:

```sh
GH_REPO=AlerrandroV/Stone-Script-Interpreter tools/release.sh COMMIT --dry-run
```
