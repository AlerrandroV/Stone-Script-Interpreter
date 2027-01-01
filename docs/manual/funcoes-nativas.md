# Funções nativas

Os nomes nativos não diferenciam maiúsculas: `math.sin` e `math.Sin` são a
mesma função. `[x]` marca um argumento opcional.

## math

| Função | Devolve |
|---|---|
| `math.Abs(x)` | o valor sem sinal |
| `math.Sign(x)` | `-1`, `0` ou `1` |
| `math.Min(a, b)`, `math.Max(a, b)` | o menor e o maior; também aceitam uma lista |
| `math.Clamp(x, min, max)` | `x` dentro dos limites |
| `math.Lerp(a, b, t)` | o ponto entre `a` e `b`; `t` vai de 0 a 1 |
| `math.Floor(x)`, `math.Ceil(x)`, `math.Round(x)` | arredonda para baixo, para cima, para o mais próximo |
| `math.FloorToInt(x)`, `math.CeilToInt(x)`, `math.RoundToInt(x)` | o mesmo, como inteiro |
| `math.Sqrt(x)` | raiz quadrada |
| `math.Pow(x, y)` | `x` elevado a `y` |
| `math.Exp(x)`, `math.Log(x, base)` | exponencial e logaritmo |
| `math.Sin(a)`, `math.Cos(a)`, `math.Tan(a)` | trigonometria, em radianos |
| `math.Asin(x)`, `math.Acos(x)`, `math.Atan(x)`, `math.Atan2(y, x)` | as inversas |
| `math.ToRad(g)`, `math.ToDeg(r)` | graus e radianos |
| `math.pi`, `math.e` | as constantes |

`Round` leva o meio para o par mais próximo: `2.5` vira `2`.

Curvas de animação, vetores, ruído, estatística e matrizes, que só existem no
`mindstone`, estão em [Matemática para jogos](matematica.md).

## string

| Função | Devolve |
|---|---|
| `string.Size(s)` | quantas letras há |
| `string.Sub(s, início, [tamanho])` | um pedaço; o início fora do texto é erro |
| `string.IndexOf(s, busca, [início])` | a posição, ou `-1`; diferencia maiúsculas |
| `string.Equals(a, b)` | `true` se são idênticos |
| `string.Split(s, [separador…], [true])` | uma lista; o `true` descarta os vazios; o separador padrão é o espaço |
| `string.Join(separador, lista, [início], [quantos])` | os itens num texto só |
| `string.Break(s, largura)` | uma lista de linhas, quebradas entre palavras |
| `string.Format(modelo, valores…)` | troca `{0}`, `{1}`… pelos valores |
| `string.ToUpper(s)`, `string.ToLower(s)`, `string.Capitalize(s)` | maiúsculas, minúsculas, primeira maiúscula; só letras sem acento |

```stonescript rodar 50x5
>`1,1,@string.Format("{0} de {1}", 3, 10)@
>`1,2,@string.Join(" | ", string.Split("a,b,,c", ",", true))@
```

## int

`int.Parse(texto)` converte texto em inteiro. Se não for um número, é erro.

## color

Cores são textos no formato `#rrggbb`.

| Função | Devolve |
|---|---|
| `color.FromRGB(r, g, b)` | a cor, com cada parte de 0 a 255 |
| `color.ToRGB(cor)` | a lista `[r, g, b]` |
| `color.Lerp(a, b, t)` | a mistura de duas cores |
| `color.Random()` | uma cor qualquer |

## storage

`storage.Get`, `storage.Set`, `storage.Has`, `storage.Incr`, `storage.Delete`
e `storage.Keys`: veja [Salvar dados](dados.md).

## file

Ler e gravar arquivos, e cuidar de pastas: `file.Read`, `file.Write`, `file.Append`,
`file.Exists`, `file.Size`, `file.Modified`, `file.List`, `file.IsFolder`,
`file.MakeFolder`, `file.Copy`, `file.Move`, `file.Delete` e `file.Export`. Veja
[Ferramentas e arquivos](ferramentas.md#ler-e-gravar).

## Type

`Type(x)` devolve o nome do [tipo](variaveis.md#tipos) de `x`.

## Números aleatórios

| Nome | Valor |
|---|---|
| `rng` | inteiro de 0 a 9999, novo a cada leitura |
| `rngf` | número de 0 a 1 |

`rng % 6 + 1` é um dado. Com `--seed N`, a sequência se repete.

## time

| Nome | Valor |
|---|---|
| `time`, `totaltime` | frames desde o início |
| `time.year`, `time.month`, `time.day` | a data do relógio local |
| `time.hour`, `time.minute`, `time.second` | a hora |
| `utc.year`, `utc.month`, `utc.day`, `utc.hour`, `utc.minute`, `utc.second` | o mesmo, em UTC |
| `time.FormatCasual(frames, [ms])` | como `2m 13s` |
| `time.FormatDigital(frames, [ms])` | como `2:13` |

As funções de formato contam 30 frames por segundo. Com `true` no segundo
argumento, mostram os milésimos.

## loc

| Nome | Valor |
|---|---|
| `loc.begin` | `true` só no primeiro frame |
| `loc.Leave()` | encerra o jogo |
| `loc.name`, `loc.id` | o `config.title` |

`loc.loop`, `loc.stars`, `loc.gp`, `loc.isQuest`, `loc.averageTime`,
`loc.bestTime` e `loc.Pause()` existem para scripts do Stone Story e aqui não
têm efeito (valem `false` ou `0`). O mesmo vale para `player.name`,
`player.direction` e `draw.Player`.

## Outros objetos

- `draw`: [Desenho e cores](desenho.md)
- `image`: [Imagens](imagens.md)
- `json`: [JSON](json.md)
- `http`: [Rede](rede.md)
- `key`, `keyboard`, `gamepad`: [Teclado e controle](teclado.md)
- `mouse`, `touch`, `input`: [Mouse e toque](mouse-e-toque.md)
- `ui`: [Referência da ui](referencia-ui.md)
- `audio`: [Som e música](som.md)
- `lua`: [Lua](lua.md)
- `config`, `screen`, `sys`, `web`: [Configuração e sistema](configuracao.md)
