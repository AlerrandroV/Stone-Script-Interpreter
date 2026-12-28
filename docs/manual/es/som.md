# Sonido y música

<!-- arte: som 7 -->

`audio` crea sonidos a partir de números y notas, y reproduce archivos WAV. Es
solo de `mindstone`: no existe en Stone Story.

```stonescript
var disparo = audio.Frequencies([1800, 900, 380], 0.03)
var tema = audio.Notes(["A3", "C4", 0, ["C4", "E4", "G4"]], 0.2, "lead")
tema.loop = true
?loc.begin
  tema.Play()
?key = primaryBegin
  disparo.Play()
```

Crea cada sonido **una vez**, fuera de condiciones que se repiten, y llama a
`Play()` cuando quieras oírlo. Un `var` al principio del script ya hace eso.

> [!NOTE]
> Los ejemplos que se ejecutan dentro de estas páginas son mudos. Copia el código
> a un archivo o a la app y ejecútalo allí.

## Efectos

| Uso | Resultado |
|---|---|
| `audio.Tone(onda, hz, seg)` | una onda: `square`, `triangle`, `saw`, `sine` o `noise` |
| `audio.Frequencies(lista, seg, [onda])` | cada número suena `seg` segundos a esa frecuencia; 0 es una pausa |
| `audio.Digits(digitos, base, seg, [onda])` | cada dígito se convierte en `dígito × base` Hz |

```stonescript
var moneda = audio.Frequencies([988, 1319], 0.08)
var explosion = audio.Tone("noise", 200, 0.4)
var pi = audio.Digits("314159", 100, 0.1)
```

Las frecuencias que bajan suenan a disparo o a caída; las que suben, a premio.
`Digits` acepta un entero o un texto. El texto conserva los ceros a la izquierda y
los números largos.

## Notas y música

| Uso | Resultado |
|---|---|
| `audio.Note(nota, seg, [timbre])` | una nota |
| `audio.Notes(lista, seg, [timbre])` | una melodía |
| `audio.NoteHz(nota)` | la frecuencia de la nota |

La nota es un nombre, como `"A4"`, `"C#5"` o `"Bb3"`, o el número MIDI, donde 69 es
el la de 440 Hz. Van de C0 a B8. Las letras son las notas:

| C | D | E | F | G | A | B |
|---|---|---|---|---|---|---|
| do | re | mi | fa | sol | la | si |

Cada elemento de `Notes` dura `seg` segundos y es:

| Elemento | Significa |
|---|---|
| `"C4"` o `60` | una nota |
| `["C4", "E4", "G4"]` | un acorde, de 1 a 8 notas |
| `"-"` | continúa el elemento anterior, para notas largas |
| `0` | silencio |

```stonescript
var tema = audio.Notes(["C4", "-", "E4", "G4", "-", "-", 0, "C5"], 0.15, "pluck")
```

### Componer tocando

El [Piano](exemplos.md#piano) escribe este código por ti: toca la melodía, grábala
y lleva a tu juego el archivo WAV o el `audio.Notes([…])` listo para pegar.

### Timbres

| Nombre | Sonido |
|---|---|
| `chip` | consola antigua; el predeterminado |
| `lead` | dos sierras un poco desafinadas, para melodías |
| `bass` | grave, con una octava por debajo |
| `pluck` | se apaga rápido, como una cuerda pulsada |
| `pad` | entra despacio, para fondos |
| `bell` | metálico |

Son electrónicos: ninguno imita un instrumento. Para crear el tuyo:

```stonescript
audio.AddSynth("silbido", "sine", 0.02, 0.1, 0.6, 0.2)
var aviso = audio.Note("C6", 0.5, "silbido")
```

`audio.AddSynth(nombre, onda, ataque, caída, sostenido, relajación)`: los tiempos
son en segundos, y el sostenido va de 0 a 1.

## Archivos WAV

`audio.Load("sonidos/puerta.wav")` lee un WAV del proyecto, de 8, 16, 24 o 32
bits, mono o estéreo. El archivo se busca en las
[mismas carpetas que `import`](arquivos.md#dónde-se-buscan-los-archivos).

[`mindstone build`](distribuir.md) lleva solo los WAV escritos en
`audio.Load("…")`, y avisa cuando la ruta se calcula o falta el archivo.

### Guardar sonidos

`sonido.Save("tema.wav")` escribe un WAV en la carpeta de datos del juego, y
`audio.Load` lo encuentra allí. El nombre termina en `.wav` y no lleva carpetas.

| Uso | Resultado |
|---|---|
| `sonido.Save(nombre)` | lo escribe; un archivo con el mismo nombre se reemplaza |
| `audio.Files()` | los nombres de los sonidos guardados, en orden |
| `audio.Rename(de, a)` | cambia el nombre; `false` si `de` no existe o `a` ya existe |
| `audio.Delete(nombre)` | lo borra; `false` si no existe |
| `sonido.Export(nombre)` | abre la pantalla de guardar del sistema, para que el jugador elija dónde poner el WAV |

`Export` devuelve `true` si existe esa pantalla: en Android, en la ventana del
ordenador y en el navegador, que descarga el archivo. En la terminal devuelve
`false`. El juego no llega a saber dónde quedó el archivo, ni si el jugador
desistió.

## Juntar sonidos

`audio.Mix(lista)` hace un solo sonido de varios. Cada elemento es
`[sonido, inicio]` o `[sonido, inicio, duración]`, en segundos:

```stonescript
var bombo = audio.Frequencies([160, 90, 50], 0.04, "sine")
var plato = audio.Tone("noise", 9000, 0.05)
var ritmo = audio.Mix([[bombo, 0], [plato, 0.25], [bombo, 0.5], [plato, 0.75, 0.02]])
?loc.begin
  ritmo.Play()
```

El resultado es lo que se oiría tocando cada uno a su hora, con el `volume`, el
`pan` y el `pitch` de cada sonido. Un sonido en `loop` necesita la duración. El
máximo es de 3 minutos.

## Controlar un sonido

| Miembro | Significado |
|---|---|
| `sonido.Play()` | suena; otra vez, suena por encima |
| `sonido.Stop()` | para todas las veces que está sonando |
| `sonido.playing` | si está sonando |
| `sonido.volume` | de 0 a 1 |
| `sonido.pan` | de -1, izquierda, a 1, derecha |
| `sonido.pitch` | de 0.1 a 10; 2 es el doble de rápido y una octava más arriba |
| `sonido.loop` | repite hasta `Stop()` |
| `sonido.length`, `sonido.rate`, `sonido.bits`, `sonido.channels` | segundos, muestras por segundo, 8/16/32 y canales |

`volume`, `pan`, `pitch` y `loop` también cambian lo que ya está sonando.

Para el juego entero:

| Uso | Significado |
|---|---|
| `audio.volume` | volumen general, de 0 a 1 |
| `audio.Stop()` | para todo |
| `audio.available` | `false` si no hay salida de sonido |

## La onda, número por número

| Uso | Resultado |
|---|---|
| `audio.FromSamples(lista, tasa, bits)` | los números son la propia onda |
| `sonido.Samples()` | los números de un sonido |
| `sonido.Convert(bits, [tasa])` | un sonido nuevo de 8, 16 o 32 bits |

Con 8 bits los números van de 0 a 255; con 16, de -32768 a 32767; con 32,
de -1 a 1. La tasa va de 1000 a 192000 muestras por segundo.

```stonescript
var onda = []
for i = 0..7999
  onda.Add(math.Sin(i * 0.3) * (8000 - i) / 8000)
var gota = audio.FromSamples(onda, 8000, 32)
```

Convertir a 8 bits deja el sonido más áspero, como en las consolas antiguas.

## Límites

- Frecuencias de 0 a 22050 Hz.
- Hasta 60 segundos por sonido generado, 3 minutos en `audio.Mix` y unos 3
  minutos en estéreo por archivo.
- 32 sonidos al mismo tiempo. Con todos ocupados, sale el más antiguo que no esté
  en `loop`.
- Los auriculares y altavoces Bluetooth retrasan el sonido de cualquier app, unos
  más que otros, y el juego no puede quitar ese retraso. Para tocar a ritmo, usa
  auriculares con cable o el altavoz.

## Dónde hay sonido

| Dónde | Sonido |
|---|---|
| Android | sí; se pausa cuando el juego sale de la pantalla |
| Ventana y terminal en Windows, macOS y Linux | sí |
| Navegador | sí, después del primer clic, toque o tecla |
| Consola, y un `mindstone` compilado sin la ventana | no |
| Dentro de un [escenario](animacao.md#escenarios-uiaddstage) | no |

Sin salida de sonido el juego funciona igual, mudo. Para escribir en un WAV lo que
tocaría un juego, usa
[`--frames N --audio ARCHIVO`](linha-de-comando.md#probar-sin-pantalla).

El ejemplo [Sonidos](exemplos.md#sonidos) es un tablero de efectos con una melodía
en los seis timbres. En [Lua](lua.md), usa `stone.audio.Tone("sine", 440, 1):Play()`.
