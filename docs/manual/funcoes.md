# Funções

<!-- arte: funcoes 7 -->

```stonescript rodar 40x4
func Dobro(n)
  return n * 2

>`1,1,O dobro de 21 é @Dobro(21)@
```

- `func` fica no nível de fora do arquivo, nunca dentro de outra função ou de
  um `?`.
- Pode ser chamada antes da linha em que aparece.
- `return` devolve um valor. Sem ele, a função devolve `null`.
- Faltou argumento, ele vale `null`. Sobrou, é erro.
- Funções podem chamar a si mesmas, até 215 níveis.

## Variáveis da função

Um `var` dentro da função começa de novo a **cada chamada**, ao contrário do
`var` do arquivo:

```stonescript rodar 40x4
var total = 0

func Somar(ate)
  var soma = 0
  for i = 1..ate
    soma = soma + i
  total = soma

Somar(10)
>`1,1,1 + 2 + ... + 10 = @total@
```

A função lê e muda as variáveis do arquivo (`total`). Se um parâmetro tiver o
mesmo nome, use `this.total` para a do arquivo.

## Funções como valores

O nome sem parênteses é a própria função. Dá para guardá-la, passá-la adiante e
chamá-la depois:

```stonescript rodar 40x4
func Alto(s)
  return string.ToUpper(s)
func Aplicar(f, valor)
  return f(valor)

>`1,1,@Aplicar(Alto, "pedra")@
```

É assim que os [componentes](interface.md) avisam o script:
`botao.SetPressed(AoClicar)`.

## Listas e objetos

Números e textos são copiados ao passar para a função. Listas e objetos, não:
se a função muda a lista, quem chamou vê a mudança.
