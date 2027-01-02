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
- `PLAYPAL` e `COLORMAP` são GPL no Freedoom e ficam de fora. As cores são
  próprias: o conversor guarda de cada textura só a luz de cada ponto, e o jogo
  dá a ela um tom escolhido por nós.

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
- Cada superfície tem um de seis tons, a luz fica na cor e os pontos vêm só da
  textura: com a luz nos pontos, tudo parecia o mesmo cinza.
- A porta azul abre sem chave até os itens existirem.
