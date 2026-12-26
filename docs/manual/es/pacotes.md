# Usar y publicar paquetes

<!-- arte: pacotes 6 -->

`mindstone pkg` instala bibliotecas de StoneScript y de Lua.

```sh
mindstone pkg search            # lista los paquetes
mindstone pkg install caixa     # instala caixa y lo que usa
mindstone pkg list
```

```stonescript trecho
var caixa = import caixa
>`2,1,@caixa.Topo(20)@
>`2,2,@caixa.Meio("Puntos: 10", 20)@
>`2,3,@caixa.Base(20)@
```

Los paquetes van a `packages/`, en la carpeta actual. El archivo `packages.cfg`
guarda lo que usa el proyecto: quien descarga el proyecto ejecuta
`mindstone pkg install` y recibe los mismos paquetes. Con `-g`, el paquete vale
para todos los proyectos.

## Paquetes del índice

| Paquete | Para qué sirve |
|---|---|
| `texto` | repetir, rellenar y centrar textos |
| `caixa` | marcos de texto |
| `json` | convertir valores a JSON (Lua) |
| [`markdown`](markdown.md) | mostrar Markdown con `ui` |

Los nombres de sus funciones están en portugués.

## Publicar

1. Crea `registry/nombre/1.0.0/` con un `main.ss` (o un `init.lua`, para Lua).
2. Añade una sección a `registry/index.txt`:

```texto
[nombre 1.0.0]
description = Qué hace el paquete, en una línea
license = MIT
author = tu nombre
depends = texto
file = main.ss nombre/1.0.0/main.ss SHA256_DEL_ARCHIVO
```

3. Abre un pull request. El CI instala todos los paquetes y comprueba los hashes.

El SHA-256 sale de `sha256sum main.ss`. **Una versión publicada no cambia**: para
corregir algo, crea una versión nueva.

Un paquete también puede estar en tu propio repositorio, con el índice apuntando a
un ZIP. El formato completo está en
[registry/README.md](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/registry/README.md).

## Seguridad

El índice y las descargas usan `https`, y cada archivo se compara con su SHA-256
antes de instalarse. Eso garantiza que el archivo es el del índice, no que el
código sea bueno: lee lo que instalas.
