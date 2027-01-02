# Crear juegos en el móvil

<!-- arte: ide 7 -->

La app MindStone hace un juego de principio a fin, sin ordenador: escribe,
prueba, guarda versiones, publica en GitHub y genera el APK. Funciona en Android
7.0 o más nuevo. La app está en portugués; aquí los nombres de sus opciones
aparecen como en la pantalla.

## Proyectos

Cada juego es un **proyecto**: una carpeta con sus scripts, archivos y paquetes.
La lista de proyectos es la primera pantalla, y los ejemplos ya vienen en ella.
Después de actualizar la app, **Exemplos** (ejemplos), en el menú ⋮ de la lista,
crea un proyecto con la versión nueva de cada uno, sin tocar los tuyos.

- **☰** abre el árbol de archivos: crear, importar, renombrar, mover, duplicar y
  borrar. Mantén pulsado un archivo para ver las opciones.
- **▶** ejecuta el archivo principal, aunque haya otro abierto. Para cambiar el
  principal, mantenlo pulsado en ☰ y elige **Usar como principal**.
- **Rodar este arquivo** (ejecutar este archivo), en el menú ⋮, ejecuta la
  pestaña actual.

El editor colorea el código, abre los archivos en pestañas y busca errores
mientras escribes: toca la barra de abajo para ir al error.

**Exportar .zip** guarda el proyecto fuera de la app, e **Importar** acepta ese
zip, uno hecho en el ordenador o un script suelto.

**Importar arquivo** (importar archivo), en ☰, trae archivos del móvil. Una imagen
puede convertirse en un script que la [dibuja con caracteres](imagens.md): elige el
nombre y el ancho, mira la vista previa y toca **Criar** (crear). Para traer el
archivo tal como es, un icono por ejemplo, toca **Só copiar** (solo copiar).

> [!WARNING]
> Desinstalar la app borra todos los proyectos. Exporta los que quieras guardar,
> o publícalos en GitHub.

## Versiones

**Versões**, en el menú ⋮ del proyecto, guarda cómo estaba el proyecto en cada
momento, sin internet.

- **Salvar versão** (guardar versión) guarda los archivos marcados con un texto
  tuyo.
- Tocar un archivo muestra las líneas que entraron (`+`) y salieron (`−`).
- **Voltar para esta versão** (volver a esta versión) deja el proyecto como
  estaba. Lo que no se había guardado se convierte antes en una versión, así que
  no se pierde nada.

Es un repositorio git de verdad: en el ordenador, `git` abre el proyecto
exportado con su historial.

## GitHub

En la pantalla Versões:

- **Publicar no GitHub** crea un repositorio, privado si no lo cambias, y envía
  todas las versiones, con el nombre y el correo grabados en ellas.
- **Enviar** manda las versiones nuevas, y **Receber** (recibir) trae las que
  llegaron desde otro dispositivo. Si los dos lados cambiaron el mismo trozo, la
  app pregunta cuál se queda.
- **Baixar do GitHub** (descargar), en el menú de la lista de proyectos, crea un
  proyecto a partir de un repositorio tuyo o de un enlace.

Para entrar, la app muestra un código, que escribes en el sitio de GitHub. Tu
contraseña no pasa por la app.

## Generar el juego

**Gerar jogo** (generar juego), en el menú ⋮ del proyecto, crea una de estas
cosas, sin internet:

| Tipo | Qué es |
|---|---|
| App de Android (`.apk`) | se instala en cualquier Android 7 o más nuevo, sin MindStone |
| Página web (`.html`) | un solo archivo, que se abre en el navegador |

Un juego sin Lua ocupa menos de 1 MB. Un error en cualquier archivo que usa
aparece con su línea: tócalo para abrir el editor en ella.

Los [sonidos](som.md) y los [archivos de texto](distribuir.md#archivos-de-texto)
que usa el juego van con él.

### project.cfg

Tus elecciones se guardan en el archivo `project.cfg` del proyecto:

| Línea | Significado |
|---|---|
| `main = main.ss` | el archivo principal |
| `name`, `version`, `icon` | nombre, versión mostrada e icono (PNG) |
| `version_code` | sube solo con cada app generada |
| `package` | la identidad de la app; no la cambies después de compartir el juego |
| `add = niveles, creditos.txt` | archivos y carpetas extra para [`file.Read`](distribuir.md#archivos-de-texto) |
| `processors = arm64` | solo móviles de 64 bits: un juego aún más pequeño |

`mindstone build` en el ordenador lee `add` y `processors` de aquí.

### La clave

Tus juegos se firman con una clave que se crea al generar la primera app. Si se
pierde, los juegos ya instalados no se podrán actualizar más. En **Chave de
assinatura** (clave de firma), en el menú ⋮, guarda una copia con contraseña y
consérvala bien: quien tenga las dos puede hacer actualizaciones de tus juegos.

## Terminal y consola

La [consola](console.md) ejecuta StoneScript línea por línea. La terminal es un
[Linux de verdad](#linux-en-la-terminal), que ya viene en la app y se abre en la carpeta
del proyecto, con estos comandos de más:

| Comando | Hace |
|---|---|
| `mindstone run ARCHIVO [ARGUMENTOS]` | ejecuta el script, con los [argumentos](ferramentas.md) en `sys.args` |
| `mindstone run --text ARCHIVO [ARGUMENTOS]` | lo ejecuta sin pantalla y muestra en la terminal lo que escribe; `--files CARPETA` elige la carpeta de los archivos |
| `mindstone check ARCHIVO` | busca errores |
| `mindstone edit ARCHIVO` | lo abre en el editor |
| `mindstone console` | va a la consola |
| `mindstone pkg …` | instala [paquetes](pacotes.md) |
| `mindstone build` | genera la app; con `--web`, la página |
| `mindstone storage` | pide acceso a los [archivos del móvil](#archivos-del-móvil) |
| `git status`, `git diff`, `git log` | qué cambió, y las versiones |
| `git commit -m "TEXTO"` | guarda una versión con todo lo que cambió |
| `git restore ARCHIVO` | deshace los cambios de un archivo |
| `git push`, `git pull`, `git clone ENLACE` | envía, recibe y descarga de GitHub |

El `git` de la tabla es el de la app, con tu cuenta de GitHub. Si instalas el de Alpine,
`git` pasa a ser ese, y el de la app sigue en `mindstone git`.

### Linux en la terminal

La terminal es [Alpine Linux](https://alpinelinux.org), un Linux pequeño que ya viene dentro
de la app: no necesita internet para abrirse ni root. La primera vez tarda unos segundos en
prepararse. Hay colores, `Tab` completa los nombres, `Ctrl+C` interrumpe y los programas de
pantalla completa funcionan. `apk` instala otros programas:

```sh
apk search python      # busca
apk add python3 nano   # instala
python3 mi_script.py
nano main.ss           # un editor de pantalla completa
apk add build-base     # compiladores de C y C++
```

Los proyectos están en `~/projects` y los juegos generados en `~/builds`. Cada proyecto tiene
su propia terminal, que sigue abierta cuando sales de la pantalla; `exit` abre otra.

La barra tiene las teclas que faltan en el teclado del móvil. `CTRL` y `ALT` valen para la
tecla siguiente: toca `CTRL` y escribe `c`. Con dos dedos cambias el tamaño de las letras, y
manteniendo el dedo sobre el texto copias y pegas.

- Los programas van más lentos que en Termux, porque cada acceso a un archivo pasa por
  un traductor, `proot`.
- El Linux no es una protección: lo que instalas en él se ejecuta con los permisos de la
  app. Instala solo lo que conoces.
- Android puede cerrar la app, con lo que esté en marcha, cuando queda en segundo plano.
- En los proyectos y en `/sdcard`, `ln` solo funciona con `-s`: Android no acepta enlaces físicos.
- No entra en la copia de seguridad de Android.
- **Refazer o Linux** (rehacer el Linux), en el menú ⋮, borra todo lo instalado y empieza de
  nuevo, sin tocar los proyectos.

### Terminal simple

Si el Linux no se abre en tu móvil, la app usa una terminal simple, con el shell de Android.
También puedes elegirla en **Terminal simples, sem o Linux** (terminal simple, sin el Linux),
en el menú ⋮. No tiene colores ni programas de pantalla completa, y los comandos de la tabla no
funcionan con `|`, `>` ni `&&`. `^C` reinicia el shell. Tiene dos comandos más:

| Comando | Hace |
|---|---|
| `wget ENLACE` | descarga un archivo a la carpeta actual; `-O NOMBRE` elige el nombre |
| `curl ENLACE` | muestra la respuesta de un sitio; `-o ARCHIVO` la guarda, y `-X`, `-H`, `-d` e `-I` funcionan como en el ordenador |

Los dos solo aceptan enlaces `https://`, y guardan solo dentro del proyecto de la carpeta actual.

### Archivos del móvil

Android oculta a la app los archivos que no son suyos, como los de `/sdcard/Download`.
Para acceder a ellos, escribe `mindstone storage`, permite el acceso en la pantalla que
se abre y vuelve. Después, `ls`, `cp` y `--files` funcionan en `/sdcard`.

Cuidado: con ese acceso, cualquier script que ejecutes en la app también puede leer,
cambiar y borrar esos archivos. Los juegos que generas no reciben el permiso. Para
quitarlo, usa los ajustes de Android.

Cuando termina un juego abierto por el IDE, la consola muestra sus errores y el
retraso del sonido: cuánto espera en la cola, cuánto tarda en oírse, si Android lo
sabe, y cuántas veces falló.
