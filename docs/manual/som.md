# Som e música

<!-- arte: som 7 -->

`audio` cria sons a partir de números e notas, e toca arquivos WAV. É só do
`mindstone`: não existe no Stone Story.

```stonescript
var tiro = audio.Frequencies([1800, 900, 380], 0.03)
var musica = audio.Notes(["A3", "C4", 0, ["C4", "E4", "G4"]], 0.2, "lead")
musica.loop = true
?loc.begin
  musica.Play()
?key = primaryBegin
  tiro.Play()
```

Crie cada som **uma vez**, fora de condições que se repetem, e chame `Play()`
quando quiser ouvi-lo. Um `var` no topo do script faz isso.

> [!NOTE]
> Os exemplos que rodam dentro destas páginas são mudos. Copie o código para
> um arquivo ou para o app e rode-o lá.

## Efeitos

| Uso | Resultado |
|---|---|
| `audio.Tone(onda, hz, seg)` | uma onda: `square`, `triangle`, `saw`, `sine` ou `noise` |
| `audio.Frequencies(lista, seg, [onda])` | cada número toca por `seg` segundos naquela frequência; 0 é pausa |
| `audio.Digits(dígitos, base, seg, [onda])` | cada dígito vira `dígito × base` Hz |

```stonescript
var moeda = audio.Frequencies([988, 1319], 0.08)
var explosao = audio.Tone("noise", 200, 0.4)
var pi = audio.Digits("314159", 100, 0.1)
```

Frequências que descem parecem tiro ou queda; as que sobem, um prêmio.
`Digits` aceita inteiro ou texto. O texto mantém os zeros à esquerda e números
longos.

## Notas e música

| Uso | Resultado |
|---|---|
| `audio.Note(nota, seg, [timbre])` | uma nota |
| `audio.Notes(lista, seg, [timbre])` | uma melodia |
| `audio.NoteHz(nota)` | a frequência da nota |

Uma nota é um nome, como `"A4"`, `"C#5"` ou `"Bb3"`, ou o número MIDI, em que
69 é o lá de 440 Hz. Vão de C0 a B8. As letras são as notas:

| C | D | E | F | G | A | B |
|---|---|---|---|---|---|---|
| dó | ré | mi | fá | sol | lá | si |

Cada item de `Notes` dura `seg` segundos e é:

| Item | Significa |
|---|---|
| `"C4"` ou `60` | uma nota |
| `["C4", "E4", "G4"]` | um acorde, de 1 a 8 notas |
| `"-"` | continua o item anterior, para notas longas |
| `0` | silêncio |

```stonescript
var tema = audio.Notes(["C4", "-", "E4", "G4", "-", "-", 0, "C5"], 0.15, "pluck")
```

### Compor tocando

O [Piano](exemplos.md#piano) faz esse código para você: toque uma melodia,
grave, e leve para o seu jogo o arquivo WAV ou o `audio.Notes([…])` pronto.

### Timbres

| Nome | Som |
|---|---|
| `chip` | console antigo; é o padrão |
| `lead` | duas serras um pouco desafinadas, para melodias |
| `bass` | grave, com uma oitava abaixo |
| `pluck` | abafa rápido, como uma corda beliscada |
| `pad` | entra devagar, para fundos |
| `bell` | metálico |

São eletrônicos: nenhum imita um instrumento. Para criar o seu:

```stonescript
audio.AddSynth("apito", "sine", 0.02, 0.1, 0.6, 0.2)
var sinal = audio.Note("C6", 0.5, "apito")
```

`audio.AddSynth(nome, onda, ataque, queda, sustentação, soltura)`: os tempos são
em segundos, e a sustentação vai de 0 a 1.

## Arquivos WAV

`audio.Load("sons/porta.wav")` lê um WAV do projeto, de 8, 16, 24 ou 32 bits,
mono ou estéreo. O arquivo é procurado nas
[mesmas pastas do `import`](arquivos.md#onde-os-arquivos-são-procurados).

[`mindstone build`](distribuir.md) leva sozinho os WAV citados em
`audio.Load("…")` e avisa quando o caminho é calculado ou o arquivo falta.

### Guardar sons

`som.Save("tema.wav")` grava um WAV na pasta de dados do jogo, e `audio.Load` o
encontra lá. O nome termina em `.wav` e não tem pastas.

| Uso | Resultado |
|---|---|
| `som.Save(nome)` | grava; um arquivo com o mesmo nome é substituído |
| `audio.Files()` | os nomes dos sons gravados, em ordem |
| `audio.Rename(de, para)` | troca o nome; `false` se `de` não existe ou `para` já existe |
| `audio.Delete(nome)` | apaga; `false` se não existe |
| `som.Export(nome)` | abre a tela de salvar do sistema, para o jogador escolher onde pôr o WAV |

`Export` devolve `true` se há essa tela: no Android, na janela do PC e no
navegador, que baixa o arquivo. No terminal devolve `false`. O jogo não fica
sabendo onde o arquivo foi parar, nem se o jogador desistiu.

## Juntar sons

`audio.Mix(lista)` faz um som só de vários. Cada item é `[som, início]` ou
`[som, início, duração]`, em segundos:

```stonescript
var bumbo = audio.Frequencies([160, 90, 50], 0.04, "sine")
var prato = audio.Tone("noise", 9000, 0.05)
var batida = audio.Mix([[bumbo, 0], [prato, 0.25], [bumbo, 0.5], [prato, 0.75, 0.02]])
?loc.begin
  batida.Play()
```

O resultado é o que se ouviria tocando cada um na sua hora, com o `volume`, o
`pan` e o `pitch` de cada som. Um som em `loop` precisa da duração. O máximo é
de 3 minutos.

## Controlar um som

| Membro | Significado |
|---|---|
| `som.Play()` | toca; de novo, toca por cima |
| `som.Stop()` | para todas as vezes em que ele está tocando |
| `som.playing` | se está tocando |
| `som.volume` | de 0 a 1 |
| `som.pan` | de -1, esquerda, a 1, direita |
| `som.pitch` | de 0.1 a 10; 2 é duas vezes mais rápido e uma oitava acima |
| `som.loop` | repete até `Stop()` |
| `som.length`, `som.rate`, `som.bits`, `som.channels` | segundos, pontos por segundo, 8/16/32 e canais |

`volume`, `pan`, `pitch` e `loop` mudam também o que já está tocando.

Para o jogo inteiro:

| Uso | Significado |
|---|---|
| `audio.volume` | volume geral, de 0 a 1 |
| `audio.Stop()` | para tudo |
| `audio.available` | `false` se não há saída de som |

## A onda, número por número

| Uso | Resultado |
|---|---|
| `audio.FromSamples(lista, taxa, bits)` | os números são a própria onda |
| `som.Samples()` | os números de um som |
| `som.Convert(bits, [taxa])` | um som novo em 8, 16 ou 32 bits |

Com 8 bits os números vão de 0 a 255; com 16, de -32768 a 32767; com 32, de -1
a 1. A taxa vai de 1000 a 192000 pontos por segundo.

```stonescript
var onda = []
for i = 0..7999
  onda.Add(math.Sin(i * 0.3) * (8000 - i) / 8000)
var gota = audio.FromSamples(onda, 8000, 32)
```

Converter para 8 bits deixa o som mais áspero, como nos consoles antigos.

## Limites

- Frequências de 0 a 22050 Hz.
- Até 60 segundos por som gerado, 3 minutos em `audio.Mix` e uns 3 minutos em
  estéreo por arquivo.
- 32 sons ao mesmo tempo. Com todos ocupados, sai o mais antigo que não está
  em `loop`.
- Fones e caixas Bluetooth atrasam o som de qualquer app, uns mais que outros, e o
  jogo não consegue tirar esse atraso. Para tocar no ritmo, use fones com fio ou o
  alto-falante.

## Onde há som

| Onde | Som |
|---|---|
| Android | tem; pausa quando o jogo sai da tela |
| Janela e terminal no Windows, macOS e Linux | tem |
| Navegador | tem, depois do primeiro clique, toque ou tecla |
| Console, e o `mindstone` compilado sem janela | não tem |
| Dentro de um [palco](animacao.md#palcos-uiaddstage) | não tem |

Sem saída de som o jogo roda igual, mudo. Para gravar num WAV o que um jogo
tocaria, use [`--frames N --audio ARQ`](linha-de-comando.md#testar-sem-tela).

O exemplo [sons](exemplos.md#sons) é uma mesa de efeitos com uma música nos
seis timbres. Em [Lua](lua.md), use `stone.audio.Tone("sine", 440, 1):Play()`.
