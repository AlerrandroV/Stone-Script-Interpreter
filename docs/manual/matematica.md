# Matemática para jogos

<!-- arte: matematica 7 -->

Além das contas comuns, `math` tem ferramentas para animar, sortear terrenos,
medir distâncias e girar coisas. Tudo nesta página é só do `mindstone` e não
existe no Stone Story. As contas básicas estão em
[Funções nativas](funcoes-nativas.md#math).

## Animar com curvas

`math.Ease(nome, t)` recebe um `t` de 0 a 1 e devolve o mesmo caminho com outro
ritmo. Compare a bola que anda igual com a que quica no fim:

```stonescript rodar 50x5
var t = (time % 60) / 60.0
var a = math.RoundToInt(t * 40)
var b = math.RoundToInt(math.Ease("outBounce", t) * 40)
>`@a@,1,#gray,o
>`@b@,3,#ffd75f,O
```

| Uso | Valor |
|---|---|
| `math.Ease(nome, t)` | uma curva de animação; `t` é limitado a 0–1 |
| `math.SmoothStep(a, b, x)` | sobe de 0 a 1 entre `a` e `b`, suave nas pontas |
| `math.Bezier(pontos, t)` | curva do primeiro ponto ao último, puxada pelos do meio |
| `math.Spline(pontos, t)` | curva que passa por todos os pontos |

As curvas são `linear`, e `in`, `out` ou `inOut` seguido de `Quad`, `Cubic`,
`Sine`, `Expo`, `Back`, `Elastic` ou `Bounce`, como `"inOutSine"`. `Back` e
`Elastic` passam um pouco de 0 ou de 1 no caminho.

Os pontos de `Bezier` e `Spline` são números ou vetores do mesmo tamanho:

```stonescript rodar 50x8
var t = (time % 90) / 90.0
var p = math.Spline([[2, 6], [15, 1], [30, 6], [46, 2]], t)
var x = math.RoundToInt(p[0])
var y = math.RoundToInt(p[1])
>`@x@,@y@,#a8e08a,*
```

## Seguir e mudar de faixa

| Uso | Valor |
|---|---|
| `math.MoveTowards(atual, alvo, passo)` | anda até `passo` em direção ao alvo, sem passar dele |
| `math.InverseLerp(a, b, v)` | onde `v` está entre `a` e `b`: 0 em `a`, 1 em `b` |
| `math.Remap(v, a, b, c, d)` | leva `v` da faixa `a`–`b` para a faixa `c`–`d` |
| `math.Mod(a, b)` | resto que nunca fica negativo com `b` positivo: `math.Mod(-1, 10)` é `9` |
| `math.Fract(x)` | o que passa do inteiro de baixo |

`Remap` serve para barras: `math.Remap(vida, 0, 80, 0, 20)` diz quantas casas
de uma barra de 20 acender.

## Ângulos

Os ângulos são em radianos. As duas funções escolhem o caminho mais curto, para
uma torre não dar a volta inteira ao passar do zero:

| Uso | Valor |
|---|---|
| `math.DeltaAngle(a, b)` | quanto girar de `a` até `b` |
| `math.LerpAngle(a, b, t)` | o ângulo entre os dois |

## Vetores

Um vetor é uma lista de números, como `[x, y]`. As funções devolvem listas
novas e nunca mudam as que receberam.

```stonescript rodar 50x9
var alvo = [40, 2]
var eu = [5, 6]
var direcao = math.Normalize(math.Sub(alvo, eu))
var tiro = math.Add(eu, math.Scale(direcao, time % 36))
var x = math.RoundToInt(tiro[0])
var y = math.RoundToInt(tiro[1])
>`5,6,#7fd7ff,A
>`40,2,#ff5f5f,X
>`@x@,@y@,#ffd75f,.
>`0,8,#gray,faltam @math.RoundToInt(math.Distance(tiro, alvo))@
```

| Uso | Valor |
|---|---|
| `math.Add(a, b)`, `math.Sub(a, b)`, `math.Scale(v, k)` | soma, subtração, multiplicação por um número |
| `math.Length(v)`, `math.Normalize(v)` | o tamanho, e o vetor com tamanho 1 |
| `math.Distance(a, b)`, `math.Distance(x1, y1, x2, y2)` | distância; a segunda forma não cria listas |
| `math.Hypot(x, y)` | tamanho do vetor `(x, y)` |
| `math.Dot(a, b)` | produto escalar |
| `math.Cross(a, b)` | produto vetorial: um número em 2D, um vetor em 3D |
| `math.Angle(a, b)` | ângulo entre dois vetores, de 0 a π |
| `math.Rotate(v, ang)` | gira um vetor 2D; na tela, no sentido do relógio |

## Ruído: terrenos e nuvens

`rng` sorteia números soltos. Já `math.Noise` muda aos poucos de um ponto para
o vizinho, o que parece natureza. As mesmas coordenadas dão sempre o mesmo
valor, em qualquer sistema, então um mapa não precisa ser salvo.

```stonescript rodar 50x9
for x = 0..49
  var n = 0
  n = math.Fractal((x + time * 0.5) * 0.06, 0.5, 4)
  var altura = 0
  altura = math.RoundToInt(4 - n * 6)
  draw.Box(x, altura, 1, 9 - altura, #3f7f4f, 1)
```

| Uso | Valor |
|---|---|
| `math.Noise(x, [y], [z])` | ruído suave entre -1 e 1 |
| `math.Fractal(x, y, oitavas)` | soma de 1 a 16 ruídos cada vez mais finos, entre -1 e 1 |

Multiplique as coordenadas por um número pequeno: nas inteiras, `Noise` é
sempre 0. Para outro mapa, some um número a elas. O exemplo
[ilha](exemplos.md#ilha) faz um mapa sem fim assim.

## Listas de números

| Uso | Valor |
|---|---|
| `math.Sum(lista)` | soma |
| `math.Mean(lista)`, `math.Median(lista)` | média e mediana |
| `math.Variance(lista)`, `math.StdDev(lista)` | variância e desvio padrão da população |
| `math.Min(lista)`, `math.Max(lista)` | menor e maior |

## Matrizes

Uma matriz é uma lista de linhas: `[[1, 0], [0, 1]]`.

| Uso | Valor |
|---|---|
| `math.Identity(n)` | matriz identidade, de 1 a 256 |
| `math.MatMul(a, b)` | produto; se `b` é um vetor, o resultado também é |
| `math.Transpose(m)`, `math.Det(m)` | transposta e determinante |
| `math.Inverse(m)` | a inversa, ou `null` se não existe |

## Números inteiros e hiperbólicas

| Uso | Valor |
|---|---|
| `math.Gcd(a, b)`, `math.Lcm(a, b)` | MDC e MMC |
| `math.IsPrime(n)` | `true` se `n` é primo |
| `math.Sinh(x)`, `math.Cosh(x)`, `math.Tanh(x)` | funções hiperbólicas |
| `math.Asinh(x)`, `math.Acosh(x)`, `math.Atanh(x)` | as inversas |

## Erros e Lua

Texto ou `null` numa lista de números, tamanhos que não combinam, lista vazia
e curva desconhecida são [erros de execução](erros.md). `Sum` de uma lista
vazia é 0.

Em [Lua](lua.md), use `stone.math.Dot({1, 2}, {3, 4})`.
