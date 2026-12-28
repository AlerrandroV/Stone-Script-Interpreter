# MindStone

## Problema

StoneScript é a linguagem de automação do Stone Story RPG e só roda dentro do
jogo. O MindStone a leva para fora: qualquer pessoa escreve, roda e distribui
programas e jogos em StoneScript, inclusive só com um celular.

## Público

- Quem já escreve StoneScript e quer rodar os scripts fora do jogo.
- Quem quer fazer jogos em caracteres, no computador ou no celular.
- Quem está aprendendo a programar. *(Suposição: o manual foi escrito pensando
  nisso, mas não houve pesquisa.)*

## Fluxos principais

| Fluxo | Resultado |
|---|---|
| Rodar um script no terminal, na janela ou no navegador | o mesmo jogo em todos |
| Criar um jogo no app de Android | projeto com editor, versões, GitHub e console |
| Gerar o jogo | executável, app Android assinado ou página web |
| Consultar o manual | site em quatro idiomas, feito em StoneScript |
| Usar e publicar pacotes | `mindstone pkg` |

## Requisitos

- A linguagem segue `docs/SPEC.md`, escrita a partir do manual público do jogo.
  Nenhum código ou arte do jogo entra aqui.
- O mesmo script se comporta igual em todos os sistemas.
- Android 7 ou mais novo. Criar e gerar jogos no celular funciona sem internet.
- Um jogo Android gerado tem menos de 1.000.000 bytes, ou até 1.200.000 com Lua.
- O app e os jogos não enviam dados de uso.
- Interface do app em português; manual em português, inglês, espanhol e russo.

## Fora

- Simular o jogo: combate, inimigos, itens e música do Stone Story.
- Loja de jogos, contas próprias e serviços pagos.
- Publicar na Play Store. *(Suposição: nunca foi pedido.)*

O que ainda falta na linguagem está em [Limitações](docs/manual/limitacoes.md).

## Aceitação de uma versão

- Todos os testes do CI e do Android passam na `main`.
- O manual descreve o que mudou, nos quatro idiomas.
- O app novo se instala por cima do anterior, com a mesma assinatura.

## Manutenção

Mude este arquivo quando mudar o objetivo, o público ou um limite. Decisões
técnicas ficam em `docs/SPEC.md` e `docs/superpowers/specs/`.
