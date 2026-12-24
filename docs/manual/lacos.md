# Laços

<!-- arte: lacos 7 -->

## Contar

`for i = a..b` repete o bloco com `i` indo de `a` até `b`, **incluindo os
dois**:

```stonescript rodar 40x4
for i = 1..5
  >`@i * 4@,1,#a8e08a,@i@
```

Se `a` é maior que `b`, a contagem desce:

```stonescript rodar 40x4
for i = 5..1
  >`@(5 - i) * 4@,1,#ff875f,@i@
```

> [!WARNING]
> Como desce sozinho, `for i = 0..lista.Count() - 1` com a lista vazia roda com
> `0` e `-1`. Teste antes se há itens, ou percorra a lista direto.

## Percorrer uma lista

```stonescript rodar 40x5
var y
y = 0
for fruta : [maçã, "pêra", uva]
  >`2,@y@,@fruta@
  y++
```

Não acrescente nem tire itens da lista enquanto a percorre.

## Sair e pular

`break` termina o laço, e `continue` pula para a próxima volta:

```stonescript rodar 40x4
for i = 1..10
  ?i % 2 = 0
    continue
  ?i > 7
    break
  >`@i * 3@,1,@i@
```

Os dois valem para o laço mais de dentro.

## Laços dentro de laços

```stonescript rodar 40x6
for y = 0..5
  for x = 0..39
    ?(x + y + time / 6) % 4 = 0
      >`@x@,@y@,#7fd7ff,░
```

## Repetir para sempre?

Não precisa: o [script inteiro](frames.md) já se repete a cada frame. Um laço
sem fim travaria a tela.
