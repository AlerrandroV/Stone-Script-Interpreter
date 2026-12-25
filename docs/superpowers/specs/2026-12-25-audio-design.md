# Áudio: desenho

Biblioteca nativa `audio`. Pedida em 25/12/2026; passa na frente da interface
(`ui`) e da rede (`http`).

## Por quê

O motor é mudo em todas as versões. Jogos feitos no celular precisam de efeitos
e música, e deve dar para fazer som só com números, sem arquivo.

O pedido, nas palavras do usuário: suporte a áudio, biblioteca nativa em 8, 16
e 32 bits, e "dígitos convertidos em frequências cruas, não sintaxe". Leitura
adotada: um número é uma frequência em Hz (ou um ponto da onda), sem notação
de notas para aprender e sem voz sintetizada. Depois ele pediu também "notas
musicais sintéticas, de nenhum instrumento específico, algo bem eletrônico":
elas são um caminho a mais, ao lado das frequências cruas.

## O que entra

| Uso | Resultado |
|---|---|
| `audio.Tone(onda, hz, seg)` | som de uma onda: `square`, `triangle`, `saw`, `sine`, `noise` |
| `audio.Frequencies(lista, seg[, onda])` | cada número da lista toca por `seg` segundos naquela frequência; 0 é pausa. Onda padrão: `square` |
| `audio.Digits(digitos, base, seg[, onda])` | cada dígito vira `dígito × base` Hz: `audio.Digits(314, 100, 0.1)` toca 300, 100 e 400 Hz |
| `audio.Note(nota, seg[, timbre])` | uma nota eletrônica. A nota é um nome (`"A4"`, `"C#5"`, `"Bb3"`) ou o número MIDI (69 é o lá de 440 Hz) |
| `audio.Notes(lista, seg[, timbre])` | melodia: cada item é uma nota, `0` para pausa, ou uma lista de notas para acorde, como `["C4", 0, ["C4", "E4", "G4"]]` |
| `audio.NoteHz(nota)` | a frequência da nota, para usar com `Frequencies` e `Tone` |
| `audio.AddSynth(nome, onda, ataque, queda, sustentacao, soltura)` | cria um timbre: tempos em segundos, sustentação de 0 a 1 |
| `audio.FromSamples(lista, taxa, bits)` | os números são a própria onda: 8 bits de 0 a 255, 16 de -32768 a 32767, 32 de -1 a 1 |
| `audio.Load(caminho)` | WAV do projeto: 8, 16, 24 e 32 bits, inteiro ou ponto flutuante, mono ou estéreo |
| `audio.volume` | volume geral, de 0 a 1 |
| `audio.available` | `false` se não há saída de som |
| `audio.Stop()` | para tudo |

Um som tem:

| Membro | Significado |
|---|---|
| `Play()`, `Stop()` | `Play` de novo toca por cima; `Stop` para todas as vezes em que ele está tocando |
| `playing` | se está tocando |
| `volume` (0 a 1), `pan` (-1 a 1), `pitch` (0.1 a 10), `loop` | mudam também o que já está tocando |
| `length`, `rate`, `bits`, `channels` | segundos, taxa, 8/16/32, 1 ou 2 |
| `Convert(bits[, taxa])` | som novo, no outro formato |
| `Samples()` | os números da onda, na faixa de `bits`; em estéreo, esquerda e direita alternadas |
| `Save(nome)` | grava um WAV na pasta de dados do jogo; `Load` também procura lá |

## Regras

- O mixer fica no motor: 44.100 Hz, estéreo, 32 sons ao mesmo tempo. Com os 32
  ocupados, o mais antigo que não está em `loop` sai; se todos estão em
  `loop`, o novo não toca.
- `Tone`, `Frequencies`, `Digits`, `Note` e `Notes` geram 16 bits, 44.100 Hz,
  mono. Nas três primeiras, a onda segue sem salto entre as frequências, e o começo, o fim e a borda
  das pausas têm 2 ms de rampa, para não estalar. `FromSamples` e `Load` tocam
  os números como estão.
- Timbres prontos, todos eletrônicos, sem imitar instrumento: `chip` (padrão,
  som de console antigo), `lead` (duas serras levemente desafinadas), `bass`
  (quadrada com uma senoide uma oitava abaixo), `pluck` (serra que abafa
  rápido), `pad` (triângulos desafinados, entrada lenta) e `bell` (metálico, por FM).
- Notas de C0 a B8 (MIDI 12 a 119), afinação igual, A4 = 440 Hz. Um acorde tem
  até 8 notas e não fica mais alto que uma nota só.
- `Notes` dura exatamente `seg` × itens, para o `loop` não perder o ritmo: a
  soltura cabe dentro do tempo da nota, em no máximo metade dele.
- `Digits` aceita inteiro ou texto. Texto mantém zeros à esquerda e números
  longos; um caractere que não é dígito é erro. A base é obrigatória, porque
  de 1 a 9 Hz ninguém ouve.
- Frequência de 0 a 22.050 Hz. Um som tem no máximo 60 s quando gerado e 64 MB.
- O caminho de `Load` é relativo à pasta do script, depois à do principal,
  depois à de dados. Caminho absoluto ou com `..` é erro, e o nome de `Save`
  não aceita `/` nem `\`: um jogo não lê nem grava fora do lugar dele.
- `mindstone build` leva para o jogo os WAV citados em `audio.Load("…")`, com
  o texto entre aspas, em StoneScript e em Lua. Um caminho calculado gera
  aviso, e um arquivo que falta também.
- A saída de som só abre quando o script toca o primeiro som. Sem placa de
  som o jogo roda igual, mudo.
- Ao sair da tela (Android), o som pausa junto com o jogo; ao fechar, para.
- Em `--frames` não há som. `--audio ARQ` grava em WAV o que o jogo tocaria.
- Erros começam com o nome da função, em inglês, como os atuais.
- Em Lua: `stone.audio.Tone("sine", 440, 1):Play()`.

## Onde toca

| Lugar | Saída |
|---|---|
| Android 7+ | `AudioTrack`, numa thread do jogo |
| Janela e terminal no PC | SDL3 (hoje compilado sem áudio) |
| Web | Web Audio; começa depois do primeiro toque ou tecla, regra dos navegadores. `Save` vai para o mesmo lugar do `storage` |
| Linux compilado sem SDL (as versões QEMU) | mudo, `available` é `false` |

## Fora

MP3 e OGG, microfone, partitura em texto, imitação de instrumentos, voz que
fala, efeitos (eco, filtro) e o som do comando `play` do Stone Story, cujos nomes são de sons do jogo original.

## Abordagens

1. **Mixer próprio no motor, com uma saída pequena por sistema (escolhida).**
   O mesmo som em todo lugar, testável sem placa de som.
2. SDL em todos os sistemas: o app Android e a web não usam SDL, e passar a
   usar custaria mais de 1 MB por jogo.
3. Tocar pelo player de cada sistema: atraso grande e som diferente em cada um.

## Limites

O APK do MindStone e cada jogo Android crescem no máximo 200 KB. C++17, sem
dependência nova em tempo de execução. Os testes conferem os números do som;
se soa bem num aparelho de verdade, só ouvindo.
