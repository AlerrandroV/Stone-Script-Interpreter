# Configuración y sistema

## config

Defínelo al principio del script. Un cambio vale desde el frame siguiente.

| Propiedad | Por defecto | Valores |
|---|---|---|
| `config.width` | 80 | de 10 a 400 columnas |
| `config.height` | 24 | de 5 a 200 líneas |
| `config.fps` | 30 | de 1 a 240 |
| `config.title` | el nombre del archivo | el título de la ventana |
| `config.background` | `""` | un color, o `""` para el fondo predeterminado |
| `config.border` | `true` | el marco alrededor de la pantalla |
| `config.orientation` | `horizontal` | `horizontal` o `vertical`; se usa en Android |
| `config.fit` | `false` | la cuadrícula ocupa toda la pantalla |
| `config.zoom` | 1 | de 1 a 4; agranda las letras con `config.fit` |

Un valor fuera del rango es un error.

### Llenar la pantalla

Con `config.fit = true`, `width` y `height` siguen el tamaño de la terminal, de la
ventana o de la página, y cambian cuando este cambia. Lee `screen.w` y `screen.h`
y coloca todo según el espacio:

```stonescript trecho
config.fit = true
>`@screen.w - 7@,@screen.h - 1@,esquina
```

Es el modo adecuado para programas con menús y texto, como este manual. La app de
Android todavía no lo tiene: allí valen `width` y `height`.

## screen

| Nombre | Valor |
|---|---|
| `screen.w`, `screen.h` | el tamaño actual, en celdas |
| `screen.i`, `screen.x` | siempre `0`; existen por los scripts de Stone Story |

## sys

| Nombre | Valor |
|---|---|
| `sys.os` | `"Linux"`, `"macOS"`, `"Windows"`, `"Android"` o `"Web"` |
| `sys.args` | los [argumentos](ferramentas.md#argumentos) del script, una lista de textos |
| `sys.isMobile`, `sys.isPC` | móvil u ordenador |
| `sys.fileUrl` | siempre `"local"` |
| `sys.Copy(texto)` | copia al portapapeles; `false` si no hay. En la terminal, depende del programa de terminal |
| `sys.ReadLine(pregunta)` | espera una línea escrita, en [programas sin pantalla](ferramentas.md#leer-lo-que-se-escribe); `null` si no hay más |

## web

Funciona solo en el [navegador](web.md). En los demás sistemas, `web.available` es
`false`, y las funciones devuelven `false` sin hacer nada.

| Nombre | Hace |
|---|---|
| `web.available` | `true` en el navegador |
| `web.path` | lo que va después del `#` en la dirección; asignarlo cambia la dirección |
| `web.language` | el idioma del navegador, como `"es-MX"` o `"ru"`; `""` fuera de él |
| `web.Open(url)` | abre un enlace `http`, `https` o `mailto` en otra pestaña |
| `web.Copy(texto)` | copia al portapapeles |

`web.path` da a cada pantalla su propia dirección, y el botón Atrás funciona:
cuando el usuario vuelve, `web.path` cambia, y el script muestra la pantalla
correcta.

```stonescript rodar 40x4
?web.available
  >`1,1,Estás en @web.path@
:
  >`1,1,Fuera del navegador (@sys.os@)
```
