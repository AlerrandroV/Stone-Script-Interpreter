# Freedoom em StoneScript: desenho

Pedido em 02/01/2027. Aprovado: medir primeiro e, se a velocidade bastar, seguir
para a E1M1 em braille.

## Medida

Uma cena de 96x27 letras (192x108 pontos), com textura e luz em cada ponto:
3,5 ms por quadro num computador, e 35 ms no motor antigo. Um quadro a 30 por
segundo tem 33 ms. Num celular falta medir.

## Caminhos

| Caminho | A favor | Contra |
|---|---|---|
| **Motor em StoneScript (escolhido)** | mostra do que a linguagem é capaz, e o jogo é um script como os outros | cada ponto custa mais que em C++ |
| Motor em Lua | parecido na velocidade | 36% do tempo vai na contagem de instruções, e o jogo leva o Lua |
| Funções nativas em C++ | o mais rápido | todo jogo carregaria um motor de Doom |

## Origem e licença

- O motor é próprio, escrito pela descrição pública do formato WAD e do método
  de desenho. Nenhum código do Doom ou de portes, que são GPL, é lido.
- Mapa e texturas vêm do Freedoom 0.13.0 (BSD de 3 cláusulas). O aviso e os
  créditos acompanham o jogo.
- `PLAYPAL` e `COLORMAP` são GPL no Freedoom e ficam de fora. As cores do jogo
  são as das imagens das texturas, que são BSD: comparado ponto a ponto com os
  PNGs do código-fonte do Freedoom, 99,5% é idêntico, e o resto difere no máximo
  5 em 255.

## Primeira entrega: andar pela E1M1

- Um conversor lê o WAD e grava o mapa e as texturas da fase em módulos `.ss`.
- Desenho da frente para trás pela árvore BSP do mapa. Cada coluna guarda o que
  ainda está livre em cima e embaixo, e chão e teto são pintados junto com a
  parede. Alturas, escadas, janelas e luz por setor.
- Andar com colisão, subir degraus de até 24 unidades, abrir portas.
- Teclado, controle e toque, como no Cripta. Braille de pontos redondos.

Depois: armas, monstros, itens, chaves e sons; por fim, outras fases.

## Conferência

O conversor tem teste com um WAD pequeno feito por ele mesmo. O jogo roda nos
testes de exemplo, e a velocidade é medida de novo com a fase de verdade.

## Primeira entrega: resultado

- A E1M1 inteira abre em 0,1 s e desenha em 6,5 ms por quadro num computador.
  Num celular ainda falta medir.
- Além das portas comuns, a fase pede elevadores, portas que abrem ao passar, um
  botão que baixa o piso e a saída. Todos usam a mesma lista de peças móveis.
- Uma varredura com as regras de andar do jogo, do início até onde dá para ir,
  chega à saída. O que fica de fora são nichos e áreas externas que o mapa só
  mostra.
- A porta azul abre sem chave até os itens existirem.

## Depois do primeiro teste no celular

Num celular rodou com fluidez, mas quase não se entendia a cena: uma cor por
letra sobre o preto, em seis tons. O que mudou:

- **Duas cores por letra.** Dos 2x4 pontos da letra, os mais claros que a média
  são o braille e os outros são o fundo, cada lado com a média das suas cores.
- **Cores de verdade,** mais vivas e com mais contraste, juntas em 256 para todas
  as texturas. Testamos 3 dígitos (`#rgb`): o arquivo fica do mesmo tamanho, e os
  tijolos e o chão ganham manchas rosa e verdes.
- **Texturas em três tamanhos.** O que está longe usa a menor, e não chuvisca.
- **Tela de 120x35,** com 57% mais pontos. O desenho faz as contas dos pontos só
  com inteiros, e um quadro leva uns 11 ms num computador.

No motor, guardar uma variável numa lista sempre passava pelo caminho dos
objetos, mesmo com um número. Agora só os objetos passam.

## Segunda entrega: texturas simples, armas e monstros

Com as texturas inteiras, a cena parecia ruído: cada letra tem duas cores, e o
grão da imagem ocupava as duas. O que mudou:

- **Paredes chapadas.** O conversor guarda a cor principal de cada textura e só as
  manchas grandes que diferem muito dela, em até três cores.
- **Pisos em quadrados** de dois tons da cor média: mostram distância e movimento.
- **Figuras** do Freedoom (BSD) pela metade do tamanho, em até oito cores e mais
  claras que o cenário. As armas já saem no tamanho da tela.
- **Atrás das paredes certas.** Cada coluna guarda, para cada parede, a distância e
  o que ficou livre atrás dela. A figura usa a última parede à sua frente.
- **Grade de 128 unidades** com as linhas do mapa, para a colisão e a linha de visão
  olharem só o que está perto.

São os 29 monstros da dificuldade média, de quatro tipos. Há punho, pistola e
escopeta, que os sargentos largam, e os itens, a chave azul, os barris e o piso
que queima. Os sons são sintetizados. A motosserra funciona, mas nesta fase fica
num penhasco que o mapa não deixa alcançar. Uma varredura alcança a chave sem
passar pelas portas azuis. Um quadro leva de 8 a 12 ms num computador.

De fora: segredos contados, luzes que piscam, música, escolha de dificuldade e
bola de fogo que fere outros monstros. Falta a terceira entrega: outras fases.

## Gráficos desenhados, como na Cripta

Mesmo simplificadas, as imagens convertidas em braille continuaram confusas. A
pedido, o desenho agora é o da Cripta, e substitui o das seções anteriores:

- Cada letra é um quadrado de uma cor só, pintado com `draw.Bg`: 120x34, sem braille.
- Uma parede tem a cor principal da textura do Freedoom e um tipo (`bloco`,
  `tijolo`, `metal`, `porta`, `caixa`, `luz`, `botao` ou `liso`), que diz as juntas.
  Ela escurece com a distância, e o chão e o teto são um degradê.
- Monstros, itens, cenário e armas são desenhados à mão, em letras, em
  `figuras.ss`. Nenhuma imagem do Freedoom é usada. Quem é ferido pisca em branco.
- Um quadro caiu de 8 a 12 ms para uns 4 ms, e o jogo, de 990 KB para 300 KB.

Os monstros só têm a vista de frente, como na Cripta.

### Sinais no fundo

A pedido, as paredes, o chão, o teto e o céu levam um sinal ao acaso em seis de cada
dez letras, num tom mais claro que o fundo (ou mais escuro, num fundo claro). São
dois conjuntos para comparar, braille e letras, mais a cor lisa: V, FUNDO ou X alterna.

- O sinal é sorteado pelo lugar no mapa, e não na tela: ele anda com a parede.
- As juntas, as figuras e a arma ficam lisas, e por isso se destacam.
