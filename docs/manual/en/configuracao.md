# Configuration and system

## config

Set these at the top of the script. A change takes effect from the next frame.

| Property | Default | Values |
|---|---|---|
| `config.width` | 80 | 10 to 400 columns |
| `config.height` | 24 | 5 to 200 lines |
| `config.fps` | 30 | 1 to 240 |
| `config.title` | the file's name | the title of the window |
| `config.background` | `""` | a color, or `""` for the default background |
| `config.border` | `true` | the frame around the screen |
| `config.orientation` | `horizontal` | `horizontal` or `vertical`; used on Android |
| `config.fit` | `false` | the grid takes the whole screen |
| `config.zoom` | 1 | 1 to 4; makes the letters larger with `config.fit` |

A value outside the range is an error.

### Filling the screen

With `config.fit = true`, `width` and `height` follow the size of the terminal,
the window or the page, and change when it changes. Read `screen.w` and
`screen.h` and lay the screen out to fit:

```stonescript trecho
config.fit = true
>`@screen.w - 6@,@screen.h - 1@,corner
```

It is the right mode for programs with menus and text, such as this manual. The
Android app does not have it yet: `width` and `height` apply there.

## screen

| Name | Value |
|---|---|
| `screen.w`, `screen.h` | the current size, in cells |
| `screen.i`, `screen.x` | always `0`; they exist for Stone Story scripts |

## sys

| Name | Value |
|---|---|
| `sys.os` | `"Linux"`, `"macOS"`, `"Windows"`, `"Android"` or `"Web"` |
| `sys.args` | the script's [arguments](ferramentas.md#arguments), a list of texts |
| `sys.isMobile`, `sys.isPC` | phone or computer |
| `sys.fileUrl` | always `"local"` |
| `sys.Copy(text)` | copies to the clipboard; `false` if there is none. In the terminal, it depends on the terminal program |
| `sys.ReadLine(question)` | waits for a typed line, in [programs without a screen](ferramentas.md#reading-what-is-typed); `null` if there are no more |

## web

Works only in the [browser](web.md). On other systems, `web.available` is
`false`, and the functions give back `false` without doing anything.

| Name | Does |
|---|---|
| `web.available` | `true` in the browser |
| `web.path` | what comes after the `#` in the address; assigning changes the address |
| `web.language` | the browser's language, such as `"en-US"` or `"ru"`; `""` outside it |
| `web.Open(url)` | opens an `http`, `https` or `mailto` link in another tab |
| `web.Copy(text)` | copies to the clipboard |

`web.path` gives each screen its own address, and the Back button works: when
the user goes back, `web.path` changes, and the script shows the right screen.

```stonescript rodar 40x4
?web.available
  >`1,1,You are at @web.path@
:
  >`1,1,Outside the browser (@sys.os@)
```
