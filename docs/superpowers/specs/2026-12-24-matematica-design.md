# Matemática avançada: desenho

Parte 1 das bibliotecas nativas. Aprovado na conversa em 24/12/2026.

## Por quê

Fazer jogos mais completos no celular sem reescrever em cada um as mesmas
contas: distância, mapas gerados, animações, médias.

As bibliotecas são três, cada uma com seu desenho, plano e testes, nesta
ordem: matemática, interface (`ui`), rede (`http`, com `wget` e `curl` também
no terminal do app). Este documento trata só da primeira.

## O que entra

Tudo fica no `math` que já existe. As funções atuais não mudam.

| Grupo | Funções |
|---|---|
| Números | `Sinh` `Cosh` `Tanh` `Asinh` `Acosh` `Atanh`, `Hypot(x, y)`, `Mod(a, b)`, `Fract(x)`, `InverseLerp(a, b, v)`, `Remap(v, a, b, c, d)`, `MoveTowards(atual, alvo, passo)` |
| Ângulos (radianos) | `DeltaAngle(a, b)`, `LerpAngle(a, b, t)` |
| Inteiros | `Gcd(a, b)` (MDC), `Lcm(a, b)` (MMC), `IsPrime(n)` |
| Vetores | `Add` `Sub` `Scale(v, k)` `Dot` `Cross` `Length` `Distance` `Normalize` `Angle(a, b)` `Rotate(v, ang)` |
| Matrizes | `Identity(n)` `Transpose` `MatMul(a, b)` `Det` `Inverse` |
| Ruído | `Noise(x[, y[, z]])`, `Fractal(x, y, oitavas)` |
| Curvas | `Ease(nome, t)`, `SmoothStep(a, b, x)`, `Bezier(pontos, t)`, `Spline(pontos, t)` |
| Estatística | `Sum` `Mean` `Median` `Variance` `StdDev`; `Min` e `Max` também aceitam uma lista |

## Regras

- Vetor é um array de números; matriz é um array de linhas. As funções
  devolvem arrays novos e nunca mudam os que receberam.
- Só com inteiros, o resultado continua inteiro onde isso faz sentido (`Mod`,
  `Add`, `Sub`, `Scale`, `Dot`, `Cross`, `Transpose`, `MatMul`, `Det`, `Sum`,
  `Gcd`, `Lcm`, `Min`, `Max`). Se não couber em 32 bits, vira número com vírgula.
- `Mod` tem o sinal do divisor: `math.Mod(-1, 10)` é `9`. Serve para mapas
  que dão a volta.
- `Cross` de dois vetores 2D é um número; de dois 3D, um vetor.
- `Distance` aceita dois vetores ou `(x1, y1, x2, y2)`, que não cria arrays.
- O vetor zero normalizado é ele mesmo. Matriz sem inversa devolve `null`.
- `MatMul(a, v)` com um vetor devolve um vetor.
- `Noise` fica entre -1 e 1, é 0 nas coordenadas inteiras, e dá o mesmo valor
  em todos os sistemas. Para outro mapa, some um número às coordenadas ou use
  o `z`. `Fractal` soma 1 a 16 oitavas, também entre -1 e 1.
- `Ease`: `linear` e `in`/`out`/`inOut` com `Quad`, `Cubic`, `Sine`, `Expo`,
  `Back`, `Elastic`, `Bounce`, como em `"outBounce"`. Maiúsculas não importam.
  `t` é limitado a 0–1.
- `Bezier` e `Spline` aceitam números ou vetores. A spline passa por todos os
  pontos; a Bézier, só pelo primeiro e pelo último.
- `Variance` e `StdDev` são da população inteira (dividem por n).
- Erros dizem a função e o motivo: texto numa lista, tamanhos diferentes,
  lista vazia, divisão por zero, curva desconhecida.
- Tudo funciona também em Lua, como `stone.math.Dot({1, 2}, {3, 4})`.

## Fora

Números complexos, precisão arbitrária, sorteio com distribuições, e
vetores com operadores (`a + b` em arrays).

## Abordagens

1. **Ampliar o `math`, em C++, com arrays comuns (escolhida).** Rápido, igual
   em todos os sistemas e sem tipo novo para aprender.
2. Um pacote escrito em StoneScript: mais lento, e cada projeto teria de instalar.
3. Tipos próprios de vetor e matriz: texto mais curto, mas mexe na linguagem
   e se afasta do StoneScript original.

## Limites

C++17 sem dependências novas. O APK do MindStone e os jogos crescem no
máximo 200 KB cada.
