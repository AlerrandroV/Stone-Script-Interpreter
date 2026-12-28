# Piano: gravações em WAV

**Por quê:** compor no Piano e usar as músicas em outros jogos do MindStone.
Hoje ele guarda uma gravação só, perdida ao sair, e o WAV de `som.Save` fica
numa pasta que o jogador não alcança.

## O Piano

- Ao parar de gravar, um modal pergunta o nome, com `musica-N` sugerido, e
  oferece ouvir, descartar e salvar. Nome repetido pergunta antes de
  substituir; descartar pede confirmação.
- **MÚSICAS** abre o gerenciador: lista com duração e timbre; ouvir, renomear,
  copiar o código, exportar e apagar, com confirmação.
- O WAV tem o tempo exato em que se tocou. O código continua ajustado ao ritmo.
- As notas ficam no `storage`, para o código existir depois.
- Até 60 segundos por gravação.

## A biblioteca de áudio

| Uso | Faz |
|---|---|
| `audio.Mix(lista)` | junta sons num só; cada item é `[som, início]` ou `[som, início, duração]`, em segundos |
| `audio.Files()` | os nomes dos WAV guardados com `Save`, em ordem |
| `audio.Rename(de, para)` | `false` se `de` não existe ou `para` já existe |
| `audio.Delete(nome)` | `false` se não existe |
| `som.Export(nome)` | abre a tela de salvar do sistema; `false` onde não há |

`Export`: seletor de arquivos no Android, janela de salvar no PC, download no
navegador. O jogo não fica sabendo onde o arquivo foi parar, e não pede
permissão nenhuma.

## Caminhos considerados

- **Exportar pela tela do sistema e importar no outro projeto** (escolhido por
  quem usa): funciona também no Piano instalado como APK.
- **Gravar direto em outro projeto da IDE:** menos toques, mas só dentro da
  IDE, e um jogo passaria a escrever fora da própria pasta.
- **WAV feito do código (`audio.Notes`):** não pediria `audio.Mix`, mas
  arredondaria o tempo e cortaria notas sobrepostas.
