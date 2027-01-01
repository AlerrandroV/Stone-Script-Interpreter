# Especificação do StoneScript (interpretador independente)

Status: **rascunho v0.1**, para revisão.

Este documento descreve a linguagem que o interpretador implementa. Ele foi
escrito do zero, com palavras próprias, a partir de duas referências públicas:

| Fonte | Versão | Papel |
|---|---|---|
| Manual oficial, <https://stonestoryrpg.com/stonescript/manual.html> | v4.35.2 (2026-09-25) | Referência principal. Em caso de conflito, prevalece. |
| <https://stonescriptmanual.com/reference/> e <https://stonescriptmanual.com/guide/> | v4.27.2 | Complemento: funções nativas por namespace e guias com exemplos. |

O texto dessas fontes não é copiado para o repositório. Os exemplos de código
deste documento são nossos, salvo trechos de uma linha usados para ilustrar uma
regra.

Cada regra tem uma marcação de origem:

- **[M]**: afirmado ou demonstrado pelo manual oficial.
- **[D]**: decisão nossa, onde o manual é omisso. Pode mudar se aparecer
  evidência em contrário.
- **[?]**: dúvida em aberto, listada na seção 12.

---

## 1. Objetivo e modelo de execução

O interpretador roda scripts StoneScript fora do jogo. Ele tem dois usos:

1. **Teste de scripts do jogo**: o estado do jogo (`loc`, `foe`, `hp`…) vem de
   um host simulado, e os comandos (`equip`, `activate`…) ficam registrados
   para inspeção.
2. **Runtime para jogos próprios**: um host que desenha a grade ASCII, lê
   entrada e expõe as APIs de desenho e UI, de modo que um jogo inteiro possa
   ser escrito em StoneScript.

### 1.1 Frames

- O script principal executa **inteiro, de cima para baixo, uma vez por
  frame**. [M]
- A taxa padrão é **30 frames por segundo**. [M] Fora do jogo, a taxa é
  configurável pelo host. [D]
- Se vários comandos de equipamento rodam no mesmo frame, vale o último. [M]
  No interpretador, isso é responsabilidade do host. Ele recebe todos os
  comandos na ordem. [D]

### 1.2 Run

Uma **run** é a sequência de frames entre um início e um fim de localização.
Variáveis declaradas com `var` mantêm valor durante toda a run (seção 6.1). Os
eventos de ciclo de vida do host são:

| Evento | Efeito |
|---|---|
| Nova run | Zera o estado das variáveis. `loc.begin` é verdadeiro no primeiro frame. [M] |
| Loop (Ouroboros) | Não zera variáveis. `loc.loop` é verdadeiro no primeiro frame. [M] |
| Recarregar script | Não zera variáveis. [M] |

---

## 2. Estrutura léxica

### 2.1 Codificação e linhas

- O código-fonte é UTF-8. [D] Caracteres não ASCII aparecem em strings e
  blocos `ascii`. [M]
- As linhas terminam em `\n`. Um `\r` antes do `\n` é ignorado. [D]

### 2.2 Comentários

- `//` até o fim da linha. [M]
- `/* ... */` em bloco, podendo cobrir várias linhas. [M] Não aninha. [D]

### 2.3 Indentação e blocos

- A indentação define os blocos. [M] Ela é o trecho de espaços e tabs no
  início da linha. O guia complementar diz que valem espaços ou tabs. [M]
- Um bloco começa quando a indentação aumenta em relação à linha que o abriu, e
  termina quando volta a um nível anterior. A quantidade de espaços por nível
  é livre (o manual usa 1 e 2 espaços), mas um recuo precisa voltar a um nível
  que já existe. [M]/[D]
- As indentações são comparadas **como texto**, sem converter tab em largura:
  um nível mais interno precisa começar exatamente com a indentação do nível de
  fora. Se duas linhas misturam tabs e espaços de um jeito que não dá para
  comparar (por exemplo, uma com tab e a outra com dois espaços), é erro. [D]
- Linhas vazias e linhas só de comentário não afetam a indentação. [D]

### 2.4 Continuação de linha: `^`

- Uma linha cujo primeiro caractere não branco é `^` é **juntada à linha
  lógica anterior**. O `^` e a indentação antes dele são removidos, e o resto
  é anexado sem espaço extra. [M]
- A continuação vale para qualquer construção: condições, expressões, textos
  de comando e blocos `ascii`. [M]

```
?loc = caves |
^loc = mine
  equip repeating
```

é o mesmo que `?loc = caves|loc = mine` seguido do bloco.

### 2.5 Quebras dentro de colchetes

- Dentro de `[` … `]`, quebras de linha e indentação são ignoradas, e uma
  vírgula final é permitida. [M] O manual mostra arrays em várias linhas sem
  `^`.
- Dentro de `(` … `)`, a mesma regra vale. [D]
- Para evitar que um colchete aberto por engano junte linhas que não deviam, a
  linha seguinte só continua a instrução se estiver **mais indentada** que ela
  ou se começar com `]` ou `)`. É o formato que o manual usa. [D]
- A regra nunca vale para prints e comandos, cujo argumento é texto cru: em
  `>( OwO`, o `(` é parte do rosto. [D]

### 2.6 Literais

| Tipo | Forma | Origem |
|---|---|---|
| Inteiro | `0`, `42`, `-7` (o `-` é operador unário) | [M] |
| Float | `5.0`, `0.4`. Exige dígito antes do ponto. | [M]/[D] |
| String com aspas | `"texto"`. Não aceita quebra de linha. | [M] |
| Booleano | `true`, `false` | [M] |
| Nulo | `null` | [M] |
| Array | `[a, b, c]`, `[]` | [M] |
| Bloco ASCII | `ascii` … `asciiend` (seção 2.8) | [M] |

Sequências de escape dentro de strings com aspas não estão documentadas. Por
enquanto, só `\n` tem significado, e apenas no texto de saída dos prints
(seção 9.3). [?]

### 2.7 Palavras soltas

Uma palavra sem aspas que não é variável, função, palavra-chave nem estado do
jogo **vale como string com o próprio texto**. [M] O manual usa isso o tempo
todo:

```
?loc = caves            // caves vira "caves"
var color = rainE1      // "rainE1"
```

Regras:

- A resolução acontece na avaliação, não na análise: se uma variável `caves`
  existir, `caves` passa a ser a variável. [D]
- Uma palavra começando com `#` (`#ffffff`, `#red`, `#rainE1`) é sempre uma
  string. [M]
- **Texto livre**: no lado direito de `var x = …`, de uma atribuição, ou em um
  argumento de chamada, se o trecho não formar uma expressão válida, o texto
  inteiro (sem espaços nas pontas) vira uma string. [M]/[D] O manual mostra
  `var message = Hello World!` e `Print(Hello World!)`. A regra exata do jogo
  não está documentada, então este é o ponto mais provável de divergência.
  [?]

### 2.8 Blocos ASCII

- `ascii` no fim de uma linha lógica abre um bloco cru. As linhas seguintes
  são lidas literalmente, sem comentários nem indentação, até uma linha que
  contenha `asciiend`. [M]
- O valor é uma string com as linhas unidas por `\n`. [M]
- O bloco pode aparecer como texto de um print, como valor de uma expressão, ou
  como elemento de array. Depois do `asciiend`, a expressão continua na linha
  seguinte com `^`. [M]

```
var frames = [ascii
 o
/|\
asciiend
^, ascii
\o/
 |
asciiend
^]
```

O caractere `#` dentro da arte significa transparência, mas isso é regra de
desenho do host, não da linguagem. [M]

### 2.9 Identificadores e palavras-chave

- Identificador: letra ou `_`, seguido de letras, dígitos ou `_`. [D]
- O ponto **não** faz parte do identificador. `foe.buffs.count` é acesso a
  membro em cadeia (seção 5.1). [D]
- Palavras-chave: `var`, `func`, `return`, `for`, `break`, `continue`,
  `import`, `new`, `this`, `true`, `false`, `null`, `ascii`, `asciiend`. [M]
- Os nomes de comando (seção 9) só são comandos **no início de uma
  instrução**. [D]

---

## 3. Instruções

```ebnf
script      = { line } ;
line        = [ statement ] NEWLINE ;
block       = INDENT line { line } DEDENT ;
(* Só condition, func_decl e for_stmt abrem blocos. Indentação depois de
   qualquer outra instrução é erro de sintaxe. [D]
   func_decl só é permitido no nível superior do arquivo, já que as funções
   são registradas ao carregar (seção 7.1). [D]
   Uma expressão sozinha numa linha precisa ser uma chamada de função. Uma
   linha como `a + 1` é erro, porque não teria efeito e quase sempre é engano.
   [D] *)

statement   = condition
            | var_decl
            | func_decl
            | for_stmt
            | "return" [ expr ]
            | "break"
            | "continue"
            | import_stmt
            | assignment
            | incdec
            | command
            | print
            | call ;                       (* só chamadas de função [D] *)

condition   = "?" expr NEWLINE block
              { ":?" expr NEWLINE block }
              [ ":" NEWLINE block ] ;

var_decl    = "var" IDENT [ "=" expr_or_text ] ;
func_decl   = "func" IDENT "(" [ IDENT { "," IDENT } ] ")" NEWLINE block ;
for_stmt    = "for" IDENT "=" expr ".." expr NEWLINE block
            | "for" IDENT ":" expr NEWLINE block ;
import_stmt = "import" path ;
path        = IDENT { "/" IDENT } ;

assignment  = lvalue "=" expr_or_text ;
incdec      = lvalue ( "++" | "--" ) ;
lvalue      = [ "this" "." ] IDENT { "." IDENT | "[" expr "]" } ;

expr_or_text = expr | RAW_TEXT ;          (* seção 2.7, texto livre *)

command     = CMD_NAME RAW_TEXT ;         (* seção 9.1 e 9.2 *)
print       = ">" RAW_TEXT ;              (* seção 9.3 *)
```

`RAW_TEXT` é o resto da linha lógica, sem análise de expressões, com a
interpolação `@expr@` aplicada na execução.

### 3.1 Condições

- `?expr` executa o bloco indentado se `expr` for verdadeira (seção 4.4). [M]
- `:?expr` é o else-if, e `:` é o else. Eles ficam no **mesmo nível** de
  indentação do `?` correspondente. [M]
- Espaço depois de `?` é permitido: `? !ai.enabled`. [M]
- Um `?` sem bloco indentado não faz nada. [D]

### 3.2 `=` como atribuição ou comparação

`=` tem dois papéis. A regra é:

- No **início de uma instrução**, `lvalue = …` é atribuição. [M]
- Em qualquer outro lugar (condições, lados direitos, argumentos), `=` é
  comparação. [M]/[D] Assim, `var ok = hp = maxhp` atribui a `ok` o resultado
  de `hp = maxhp`.

### 3.3 `!` como negação ou diferença

- Em posição de prefixo, `!` é negação: `?!ai.enabled`. [M]
- Entre dois operandos, `!` é "diferente de" (ou "não contém"): `?foe ! poison`.
  [M]

---

## 4. Expressões

### 4.1 Gramática

```ebnf
expr        = or_expr ;
or_expr     = and_expr { "|" and_expr } ;
and_expr    = cmp_expr { "&" cmp_expr } ;
cmp_expr    = add_expr [ cmp_op add_expr ] ;
cmp_op      = "=" | "!" | "<" | ">" | "<=" | ">=" ;
add_expr    = mul_expr { ( "+" | "-" ) mul_expr } ;
mul_expr    = unary { ( "*" | "/" | "%" ) unary } ;
unary       = ( "!" | "-" ) unary
            | postfix ;
postfix     = primary { "." IDENT [ args ] | "[" expr "]" | args } ;
args        = "(" [ expr_or_text { "," expr_or_text } ] ")" ;
primary     = NUMBER | STRING | "true" | "false" | "null"
            | IDENT | "this" | array | ascii_block
            | "new" path | "import" path
            | "(" expr ")" ;
array       = "[" [ expr { "," expr } [ "," ] ] "]" ;
```

### 4.2 Precedência

Da maior para a menor:

| Nível | Operadores | Associatividade | Origem |
|---|---|---|---|
| 1 | `.` membro, `[]` índice, `()` chamada | esquerda | [D] |
| 2 | `!` negação, `-` unário | direita (prefixo) | [D] |
| 3 | `*` `/` `%` | esquerda | [D] |
| 4 | `+` `-` | esquerda | [D] |
| 5 | `=` `!` `<` `>` `<=` `>=` | **não associativa** | [D] |
| 6 | `&` | esquerda | [M] (`&` antes de `|`) |
| 7 | `\|` | esquerda | [M] |

O manual só garante a relação entre `&` e `|`, e que parênteses mudam a ordem.
O restante segue a convenção usual e combina com todos os exemplos do manual,
como `?time % 8 < 4` e `?hp < maxhp - 5`.

Comparações em cadeia (`a < b < c`) são erro de sintaxe. [D]

### 4.3 Avaliação de `&` e `|`

Curto-circuito: o lado direito só é avaliado se for necessário. [D] O manual
não diz. Isso importa quando o lado direito chama uma função com efeito.

### 4.4 Verdade

Valores **falsos**: `false`, `null`, `0`, `0.0` e a string vazia `""`. O
resto é verdadeiro, inclusive arrays vazios e objetos. [D]

O manual usa `?foe`, `?pickup` e `?harvest` para "existe um alvo". Isso
funciona se o host devolver `null` ou `""` quando não há alvo. [M]/[D]

---

## 5. Valores e tipos

| Tipo | `Type(x)` | Notas |
|---|---|---|
| inteiro | `"int"` | 32 bits com sinal. [D] |
| float | `"float"` | O manual não lista `float` em `Type()`, então o nome é decisão nossa. [?] Internamente é `double`. [D] |
| string | `"string"` | Imutável. |
| booleano | `"bool"` | |
| nulo | `"null"` | |
| função | `"function"` | Funções são valores. O nome de uma função sem `()` é a própria função, e pode ser passado como argumento, por exemplo `button.SetPressed(AoClicar)`. [M] Uma variável ou parâmetro que guarda uma função pode ser chamado com `()`. [D] |
| objeto | `"object"` | Instâncias de `import`/`new`, objetos do host. |
| array | `"array"` | Não aparece na lista de `Type()`; o nome é decisão nossa. [?] |

Os nomes retornados por `Type()` são os do manual, exceto `float` e `array`. [M]/[D]

### 5.0 Conversão para texto

Usada em `@…@`, em `+` com strings e nas comparações com strings.

| Valor | Texto | Origem |
|---|---|---|
| inteiro | decimal | |
| float | até 7 dígitos significativos, sem zeros à direita: `2.5`, `0.3333333`, `5` | [M] Os exemplos de `math` do manual mostram `1.107149` e `2.321928`. |
| booleano | `true` / `false` | [D] |
| `null` | `null` | [D] |
| array | `[1, 2, 3]` | [D] |
| objeto de script | resultado de `ToString()`, ou o nome do script | [M]/[D] |
| namespace do host | o próprio nome, como `int` | [M] É o que faz `?Type(a) = int` funcionar, já que `int` também é o namespace de `int.Parse`. |

### 5.1 Acesso a membro

- `a.b` lê o membro `b` do objeto `a`. [M]
- Objetos do host podem ser **valor e namespace ao mesmo tempo**. `item.left`
  vale o nome do item quando usado como texto, e também tem `item.left.gp`.
  O objeto converte para string via `ToString()` (seção 7.3). [M]/[D]
- Ler um membro que não existe é erro de execução. [D]

### 5.2 Aritmética

- `int op int` dá `int`. Se um dos lados é float, o resultado é float. [M]
- Divisão de inteiros **arredonda para baixo** (piso). [M] O manual só tem
  exemplo com positivos, então o comportamento com negativos (piso ou
  truncamento) precisa de confirmação. [?]
- Divisão ou módulo por zero é erro de execução. [D]
- Estouro de inteiro dá a volta (complemento de dois). [D]

### 5.3 `+` com strings

Se um dos lados de `+` é string, o outro é convertido para texto e os dois são
concatenados. [M] A avaliação é da esquerda para a direita, então
`1 + 2 + " x"` dá `"3 x"`, e `" x" + 1 + 2` dá `" x12"`. [D]

### 5.4 Comparações

| Operandos | `=` | `!` | `< > <= >=` |
|---|---|---|---|
| número e número | igualdade numérica | diferença | ordem numérica |
| string e string | **contém**, sem diferenciar maiúsculas | não contém | ordem lexicográfica [D] |
| booleanos | igualdade | diferença | erro [D] |
| `null` e qualquer | igual só a `null` | | erro [D] |
| objeto e string | compara `ToString()` como string [D] | | |
| número e string | converte o número para texto e usa a regra de strings [?] | | |

Sobre strings:

- `a = b` é verdadeiro se `b` aparece dentro de `a`, sem diferenciar maiúsculas
  e minúsculas. [M] O manual usa `?loc=rocky` e `?loc=Rocky` para o mesmo
  lugar, e documenta `string.Equals` como a comparação exata, que diferencia
  maiúsculas. O exemplo `?key=begin`, descrito como "qualquer tecla acabou de
  ser pressionada", só funciona assim: `key` vale `leftBegin`, `upBegin` etc.,
  e todos contêm `begin`.
- Para a comparação, a ordem importa: o lado esquerdo é onde se procura. [D]

### 5.5 Arrays

Arrays são referências mutáveis, com índice a partir de 0. [M]

| Operação | Efeito |
|---|---|
| `a[i]` | Lê a posição `i`. Fora do intervalo é erro. [M]/[D] |
| `a.Add(v)` | Acrescenta no fim. [M] |
| `a.Insert(i, v)` | Insere em `i`, deslocando o resto. [M] |
| `a.RemoveAt(i)` | Remove e devolve o valor em `i`. [M] |
| `a.Emplace(i, v)` | Substitui o valor em `i`. [M] |
| `a.Clear()` | Esvazia o array. [M] |
| `a.Contains(v)` | `true` se `v` está no array. [M] |
| `a.IndexOf(v)` | Posição da primeira ocorrência, ou `-1`. [M] |
| `a.Count()` | Número de elementos. [M] |
| `a.Sort()` | Ordena crescente. Com tipos misturados, a ordem não é definida. [M] |

- `a[i] = v` como instrução **não aparece no manual**, que usa `Emplace`. Vamos
  aceitar como atalho de `Emplace`. [D]
- `Contains` e `IndexOf` usam igualdade exata, não a regra "contém" de `=`.
  [D]

---

## 6. Variáveis e escopo

### 6.1 `var`

- `var x` declara `x`, com valor inicial `null`. [M]/[D]
- `var x = expr` **só avalia e atribui na primeira vez** que aquela linha
  executa na run. Nos frames seguintes, a linha não faz nada. [M]
- O estado de cada declaração fica ligado ao **ponto de declaração** no código,
  não ao nome. [D]
- Duas linhas `var` com o mesmo nome se referem à mesma variável. Cada linha
  aplica seu valor inicial só na primeira vez que ela mesma executa. [D]
- Usar uma variável antes da sua linha `var` ter executado pela primeira vez
  faz o nome ser lido como palavra solta (seção 2.7). [D]

### 6.2 Escopos

| Escopo | Conteúdo | Vida |
|---|---|---|
| Script | `var` e `func` do nível superior de um arquivo | A run inteira. [M] |
| Função | Parâmetros, e `var` dentro da função | Uma chamada. [D] |
| Loop `for` | A variável de iteração | O loop. [M] |
| Bloco `?` | Não cria escopo. Um `var` dentro de `?` pertence ao script ou à função em volta. [D] | |

- Cada arquivo importado tem o próprio escopo de script, isolado dos outros.
  [M]
- Dentro de uma função, nomes sem prefixo procuram primeiro na função e depois
  no script. `this.x` vai direto ao script. [M]
- `var` dentro de uma função é reinicializado a cada chamada. [D] O manual não
  fala disso. [?]

### 6.3 Resolução de nomes

Um identificador é procurado nesta ordem: [D]

1. variáveis locais (loop, função);
2. variáveis e funções do script;
3. estado do jogo e namespaces nativos do host (`hp`, `foe`, `math`, `string`…);
4. se nada for encontrado, o próprio texto como string (seção 2.7).

**Nomes do host não diferenciam maiúsculas** (estado do jogo e namespaces
nativos). [M] O próprio manual escreve `math.sin(…)` para a função documentada
como `math.Sin`, e `totalTime` para o estado `totaltime`. Variáveis e funções
do usuário diferenciam maiúsculas. [D]

O estado do jogo é somente leitura, e atribuir a ele é erro. [M] Mas objetos do
host podem ter **propriedades graváveis**, que o host declara como tal. [M]
Exemplos do guia: `sys.cacheRemoteFiles = !sys.cacheRemoteFiles` e
`button.text = "Jogar"`. Atribuir a uma propriedade que o host não declarou
como gravável é erro. [D]

---

## 7. Funções

### 7.1 Declaração e chamada

- `func Nome(a, b)` seguido de um bloco. [M]
- As funções são **registradas ao carregar o script**, antes do primeiro
  frame. Elas podem ser chamadas antes da linha em que foram declaradas. [D]
- Passar menos argumentos que parâmetros deixa os que faltam em `null`.
  Passar mais é erro. [D]
- Os argumentos são passados por valor. Arrays e objetos são referências,
  então a função pode alterá-los. [D]

### 7.2 Retorno

- `return expr` devolve o valor. `return` sozinho, ou o fim do bloco, devolve
  `null`. [M]/[D]

### 7.3 `ToString()`

Se um objeto de script define `func ToString()`, esse valor é usado quando o
objeto vira texto: em `@obj@`, em concatenação e em comparações com strings.
[M]

### 7.4 Limite de pilha

A profundidade máxima de chamadas é **215**. Passar disso é erro de execução.
[M] O valor está assim no manual. É baixo, mas é o documentado.

---

## 8. Loops

### 8.1 `for v = a..b`

- `a` e `b` são avaliados **uma vez**, no início. [D]
- Se `a <= b`, `v` cresce de 1 em 1. Se `a > b`, `v` diminui de 1 em 1. Os dois
  extremos são incluídos. [M]
- A cada volta, o loop continua enquanto `v` estiver no intervalo `[a, b]`
  (ou `[b, a]`). Assim, atribuir um valor fora do intervalo a `v` dentro do
  corpo encerra o loop, como o manual demonstra. [M]
- `v` não pode ser declarado antes do loop e só existe dentro dele. [M]
- Os espaços em volta de `..` são opcionais: `x/2 .. x/2 + 6`. [M]

### 8.2 `for v : arr`

Percorre os elementos de `arr` em ordem. [M] Alterar o array durante o loop tem
comportamento indefinido. [D]

### 8.3 `break` e `continue`

Funcionam no loop mais interno. [M] Fora de um loop, são erro de sintaxe. [D]

---

## 9. Comandos e prints

Comandos são **efeitos enviados ao host**. Fora do jogo, o host simulado só os
registra. [D]

### 9.1 Argumento como texto

O resto da linha depois do nome de um comando é **texto cru**, com estas
transformações, nesta ordem: [M]/[D]

1. Cada `@expr@` é substituído pelo valor da expressão, convertido em texto. A
   expressão pode ser qualquer `expr` (`@foe.debuffs.GetCount("x")@`,
   `@this.a@`). [M] Os pares são procurados da esquerda para a direita.
2. Um `@` **sem par** fica no texto como está. [M] O exemplo de movimento estilo
   rogue-like desenha o personagem com `` >`@x@,@y@,#ffffff,@ ``: os dois
   primeiros pares são interpolados, e o último `@` é o próprio desenho.
3. Se o trecho entre dois `@` não for uma expressão válida, os dois `@` e o
   trecho ficam no texto como estão. [D]
4. Nos **comandos**, espaços nas pontas são removidos. Nos **prints**, o texto
   depois do `>` é mantido como está, porque espaços iniciais podem fazer
   parte do desenho. [D]

### 9.2 Lista de comandos

| Comando | Argumento | Origem |
|---|---|---|
| `equip`, `equipL`, `equipR` | Critérios de busca separados por espaço, até 7. | [M] |
| `loadout` | Número. | [M] |
| `activate` | `potion`, `P`, `left`, `L`, `right`, `R`, ou ID de habilidade. | [M] |
| `brew` | Ingredientes separados por `+`. | [M] |
| `play` | Som e tom opcional (padrão 100). | [M] |
| `disable X` / `enable X` | `abilities`, `banner`, `diagnostics`, `hud [opts]`, `loadout input`, `loadout print`, `npcDialog`, `pause`, `player`. | [M] |

A sintaxe dos critérios de busca (`*7`, `+13`, `-big`, `poison`, `D`, `dL`…) é
interpretada pelo host, não pela linguagem. [D]

### 9.3 Prints

| Forma | Destino | Origem |
|---|---|---|
| `>texto` | Linha de mensagem no topo da tela. | [M] |
| `>(rosto` | Expressão facial do jogador. | [M] |
| `>oX,Y,[#cor,]texto` | Relativo ao jogador. | [M] |
| `>hX,Y,[#cor,]texto` | Relativo ao jogador, na camada da cabeça. | [M] |
| `` >`X,Y,[#cor,]texto `` | Relativo ao canto superior esquerdo da tela. | [M] |
| `>cX,Y,[#cor,]texto` | Relativo ao centro da tela. | [M] |
| `>fX,Y,[#cor,]texto` | Relativo à cabeça do inimigo alvo. | [M] |

Regras:

- A interpolação `@…@` acontece **antes** de separar `X`, `Y` e cor. Assim,
  coordenadas e cor podem vir de variáveis: `` >`@x@,@y@,#@cor@,Oi ``. [M]
- `X` e `Y` são inteiros, e podem ser negativos. [M]
- A cor é opcional. Ela é reconhecida se o terceiro campo começar com `#`. As
  formas são `#rrggbb`, as constantes `#white`, `#cyan`, `#yellow`, `#green`,
  `#blue`, `#red`, e `#rainXX`. [M] Um exemplo do manual usa também
  `#magenta`, então a lista oficial não é completa. [M] Nomes de cor
  desconhecidos são resolvidos pelo host. [D]
- O texto pode ser um bloco `ascii`. [M]
- `\n` no texto quebra a linha na hora de desenhar. [M]

---

## 10. Importação

- `import Caminho/Nome` carrega `Caminho/Nome.txt` a partir da pasta de
  scripts. [M] Fora do jogo, as extensões tentadas são `.ss`, `.txt` e
  `.stone`, nessa ordem. As pastas procuradas são: a pasta do script que faz
  o import, a pasta do script principal, as subpastas `Stonescript` e
  `packages` dela, as pastas passadas com `-I` e a pasta global de pacotes
  (`mindstone pkg -g`). [D]
- Em cada pasta, depois de `Nome.ss`, `.txt` e `.stone`, tenta-se
  `Nome/main.ss` (e `.txt`, `.stone`): é assim que `import caixa` carrega o
  pacote `packages/caixa/main.ss`. [D] Veja a seção 15.12.
- **`import`** devolve **sempre a mesma instância** do arquivo, que é executada
  a cada frame como parte do script que a importou. [M]
- **`new`** cria uma **instância nova** a cada chamada. O corpo dela executa
  **uma única vez**, na criação. [M]
- Ambos podem ser usados como expressão: `var p = import PrintUtil`. Como
  instrução, `import X` só carrega e executa. [M]
- Os membros de uma instância são suas variáveis e funções de nível superior:
  `p.LowerLeft(…)`, `v.x`. [M]
- Importação circular é erro. [D]
- No jogo, `sys.SetFileUrl(…)` permite importar scripts de uma URL. [M] O
  interpretador não faz acesso à rede por padrão. Importação remota fica fora
  da v0.1 e, se entrar, será opcional e desligada por padrão. [D]

---

## 11. Erros

- **Erros de sintaxe** impedem o script de carregar, e são relatados com
  arquivo, linha e coluna. [D]
- **Erros de execução** interrompem **o frame atual**. Eles são relatados com
  linha e coluna, e o próximo frame roda normalmente. [D] No jogo, os erros
  recentes aparecem numa lista, e o script continua ativo. [M]

---

## 12. Dúvidas em aberto

Estas dúvidas só se resolvem testando no jogo ou com uma fonte mais detalhada.

1. **Texto livre** (seção 2.7): em que situações exatamente o jogo trata o lado
   direito de `var`/atribuição, ou um argumento, como texto cru?
2. **Divisão inteira com negativos**: piso ou truncamento? Por exemplo,
   `-5 / 2` dá `-3` ou `-2`?
3. **`Type()` de float e de array**: que string devolve?
4. **Comparação entre número e string**: `?hp = "10"`?
5. **`var` dentro de função**: reinicializa a cada chamada?
6. **`@` em textos de comando**: o `@` sem par é literal (seção 9.1), mas não
   está documentado como escrever um par de `@` que não seja interpolação.
7. **Escapes em strings com aspas**: `\"`, `\\`?
8. **Ordem de strings** com `<` e `>`: o jogo permite?
9. **Lista completa de constantes de cor**: o manual cita seis, mas usa
   `#magenta` em outro exemplo.

---

## 13. Fora do escopo da v0.1

Estas partes ainda não foram implementadas. Elas usam a mesma sintaxe de
chamada das funções nativas que já existem:

- Namespaces específicos do jogo: `music`, `ambient`, `te`, `event`, `item`,
  `BigNumber`, e as funções de `key` (`key.Bind`, `key.GetKeyAct`…).
- Estado de combate do jogo (`hp`, `foe`, `item`, `harvest`, `pickup`…) e os
  efeitos dos comandos `equip`, `activate`, `brew`, `play`. Isso só faz sentido
  com um host que simule o jogo.

---

## 14. Biblioteca padrão

Implementada conforme o manual, com estas decisões:

| Namespace | Funções | Decisões |
|---|---|---|
| `math` | `Abs`, `Acos`, `Asin`, `Atan`, `Atan2`, `Ceil`, `CeilToInt`, `Clamp`, `Cos`, `e`, `Exp`, `Floor`, `FloorToInt`, `Lerp`, `Log`, `Max`, `Min`, `pi`, `Pow`, `Round`, `RoundToInt`, `Sign`, `Sin`, `Sqrt`, `Tan`, `ToDeg`, `ToRad` | `Abs`, `Clamp`, `Max`, `Min` e `Sign` devolvem inteiro quando todos os argumentos são inteiros. `Round` arredonda meio para o par mais próximo (`2.5` → `2`), como o motor do jogo. As funções que o jogo não tem estão na seção 14.2. [D] |
| `string` | `Break`, `Capitalize`, `Equals`, `Format`, `IndexOf`, `Join`, `Size`, `Split`, `Sub`, `ToLower`, `ToUpper` | Posições e tamanhos contam glifos (code points UTF-8), não bytes. [M] `Format` aceita `{0}`, `{1}`…; especificadores como `{0:N2}` são ignorados. `ToLower`/`ToUpper`/`Capitalize` só mudam letras ASCII. [D] |
| `int` | `Parse` | Erro se o texto não for um inteiro de 32 bits. [M] |
| `color` | `FromRGB`, `ToRGB`, `Lerp`, `Random` | Cores são strings `#rrggbb`. [M] |
| `storage` | `Delete`, `Get`, `Has`, `Incr`, `Keys`, `Set` | Cada script tem seu espaço de chaves e seu arquivo, com o nome tirado do caminho do script. [M] No IDE Android, o caminho conta a partir da pasta do projeto: mover ou renomear o projeto não perde os dados. Só guarda números, texto, booleanos e `null`. [D] |
| `file` | `Read`, `Exists`, `Write`, `Append`, `List`, `IsFolder`, `MakeFolder`, `Copy`, `Move`, `Delete`, `Size`, `Modified`, `Export` | Extensão do mindstone: arquivos e pastas. Ver seção 14.7. [D] |
| global | `Type` | Ver seção 5. |
| `audio` | `AddSynth`, `available`, `Delete`, `Digits`, `Files`, `Frequencies`, `FromSamples`, `Load`, `Mix`, `Note`, `NoteHz`, `Notes`, `Rename`, `Stop`, `Tone`, `volume` | Extensão do mindstone: sons e música. Ver seção 14.3. [D] |
| `image` | `New` | Extensão do mindstone: imagens feitas de caracteres. Ver seção 14.4. [D] |
| `json` | `Parse`, `Text`, `Object` | Extensão do mindstone: ler e escrever JSON. Ver seção 14.5. [D] |
| `http` | `Get`, `Post`, `Request`, `Download`, `Encode`, `available` | Extensão do mindstone: a rede. Ver seção 14.6. [D] |
| `lua` | `Run`, `Eval`, `Import`, `Call`, `Get`, `Set`, `Console`, `version` | Extensão do mindstone: Lua 5.4 embutido. Ver seção 14.1. [D] |

### 14.1 Lua (`lua`) [D]

Extensão do mindstone, não existe no jogo. O interpretador Lua 5.4.7
(licença MIT, em `third_party/lua`) vem dentro do `mindstone`, do app Android
e da página web.

- **Um estado Lua por jogo**, criado no primeiro uso. Ele dura enquanto o
  jogo roda: variáveis globais do Lua passam de um frame para o outro.
- **Do StoneScript para o Lua:**
  - `lua.Run(código)` roda um trecho e devolve o primeiro valor do `return`
    (ou `null`).
  - `lua.Eval(expressão)` devolve o valor da expressão.
  - `lua.Import(nome)` carrega um módulo com o `require` do Lua e devolve o
    que ele retorna. `nome` aceita `a.b` ou `a/b`.
  - `lua.Call(nome, args…)` chama uma função global (ou `tabela.função`).
  - `lua.Get(nome)` e `lua.Set(nome, valor)` leem e mudam globais do Lua.
  - `lua.Console(código)` é como `Eval` se o código for uma expressão, e como
    `Run` se não for. É o que o `.lua` do console usa.
  - `lua.version` é `"Lua 5.4.7"`.
- **Módulos:** `require` procura, nas mesmas pastas do `import` (seção 10),
  `nome.lua`, `nome/init.lua` e `nome/main.lua`. Assim um pacote Lua
  instalado com `mindstone pkg` fica em `packages/nome/init.lua`. Dentro de um
  pacote, os outros arquivos dele são `require("nome.arquivo")`. Depois das
  pastas do mindstone, valem as do `package.path` do Lua.
- **Valores, do Lua para o StoneScript:** `nil` vira `null`; booleanos, textos
  e números passam iguais (inteiros fora de 32 bits viram número com
  vírgula). Uma tabela que é só uma lista `1..n`, sem metatabela, vira um
  **array** (cópia). As outras tabelas viram um objeto que continua sendo a
  tabela: `t.campo` lê, `t.campo = x` muda e `t.F(a)` chama. Se `F` vem da
  metatabela (um método de classe), a tabela vai como primeiro argumento,
  como `t:F(a)` no Lua. Funções viram valores chamáveis: `f(1)`.
- **Valores, do StoneScript para o Lua:** `null` vira `nil`; arrays viram
  tabelas novas (o primeiro item é `t[1]`); tabelas e funções Lua voltam a
  ser elas mesmas; os outros objetos (scripts, `math`, `storage`…) viram um
  `userdata` com os mesmos membros: `obj.x`, `obj.F(1)` ou `obj:F(1)`.
- **Do Lua para o StoneScript**, pelo global `stone`, que representa o script
  que chamou o Lua:
  - `stone.x` lê a variável `x` do script (ou um global, como `stone.math`),
    e `stone.x = 1` muda ou cria a variável.
  - `stone.F(1)` chama a função `F` do script.
  - `stone.print(…)` e o `print` do Lua desenham como `>` (no console,
    escrevem a linha).
  - `stone.eval(expressão)` e `stone.run(código)` rodam StoneScript no
    script que chamou.
- **Erros:** um erro no Lua vira um erro de execução na linha do StoneScript
  que chamou, com o prefixo `lua:`. Um erro do StoneScript dentro de uma
  chamada vinda do Lua vira um erro do Lua, que pode ser pego com `pcall`.
- **Limites:** cada chamada do StoneScript para o Lua pode durar até 5
  segundos; depois disso vira erro (evita que um laço infinito trave o jogo).
  `os.exit` não existe, para não fechar o jogo. As outras bibliotecas padrão
  do Lua (`io`, `os`, `string`, `table`, `math`, `utf8`, `coroutine`,
  `debug`) estão disponíveis.
- `mindstone build` inclui no jogo os módulos de `lua.Import("…")` e de
  `require("…")` escritos com o nome entre aspas.

### 14.2 Matemática avançada (`math`) [D]

Extensão do mindstone: estas funções **não existem no Stone Story**. Um vetor
é um array de números e uma matriz é um array de linhas. As funções devolvem
arrays novos e nunca mudam os que receberam.

| Uso | Valor |
|---|---|
| `math.Sinh(x)`, `Cosh`, `Tanh`, `Asinh`, `Acosh`, `Atanh` | funções hiperbólicas |
| `math.Hypot(x, y)` | tamanho do vetor `(x, y)`: `math.Hypot(3, 4)` é `5` |
| `math.Mod(a, b)` | resto com o sinal de `b`, igual a `a % b`: `math.Mod(-1, 10)` é `9` |
| `math.Fract(x)` | o que passa do inteiro de baixo: `math.Fract(-0.25)` é `0.75` |
| `math.InverseLerp(a, b, v)` | onde `v` está entre `a` e `b`: 0 em `a`, 1 em `b`. Com `a = b`, é 0 |
| `math.Remap(v, a, b, c, d)` | leva `v` da faixa `a`–`b` para a faixa `c`–`d` |
| `math.MoveTowards(atual, alvo, passo)` | anda até `passo` em direção ao alvo, sem passar dele. Com `passo` negativo, fica parado |
| `math.DeltaAngle(a, b)` | o caminho mais curto do ângulo `a` ao `b`, em radianos |
| `math.LerpAngle(a, b, t)` | como `Lerp`, pelo caminho mais curto |
| `math.Gcd(a, b)`, `math.Lcm(a, b)` | MDC e MMC, sempre positivos |
| `math.IsPrime(n)` | `true` se `n` é primo |
| `math.Add(a, b)`, `math.Sub(a, b)`, `math.Scale(v, k)` | soma, subtração e multiplicação por um número |
| `math.Dot(a, b)` | produto escalar |
| `math.Cross(a, b)` | produto vetorial: um número em 2D, um vetor em 3D |
| `math.Length(v)`, `math.Normalize(v)` | tamanho, e o vetor com tamanho 1. O vetor zero continua zero |
| `math.Distance(a, b)`, `math.Distance(x1, y1, x2, y2)` | distância entre dois pontos. A segunda forma não cria arrays |
| `math.Angle(a, b)` | ângulo entre dois vetores, de 0 a π. Com o vetor zero, é 0 |
| `math.Rotate(v, ang)` | gira um vetor 2D. Na tela, onde `y` cresce para baixo, gira no sentido do relógio |
| `math.Identity(n)` | matriz identidade, de 1 a 256 |
| `math.Transpose(m)`, `math.Det(m)` | transposta e determinante |
| `math.MatMul(a, b)` | produto de matrizes. Se `b` é um vetor, o resultado também é |
| `math.Inverse(m)` | matriz inversa, ou `null` se não existe |
| `math.Noise(x[, y[, z]])` | ruído suave entre -1 e 1, que é 0 nas coordenadas inteiras |
| `math.Fractal(x, y, oitavas)` | soma de 1 a 16 ruídos cada vez mais finos, entre -1 e 1: terrenos e nuvens |
| `math.Ease(nome, t)` | curva de animação, com `t` limitado a 0–1 |
| `math.SmoothStep(a, b, x)` | sobe de 0 a 1 entre `a` e `b`, suave nas pontas |
| `math.Bezier(pontos, t)` | curva que sai do primeiro ponto e chega ao último, puxada pelos do meio |
| `math.Spline(pontos, t)` | curva que passa por todos os pontos |
| `math.Sum(lista)` | soma; de uma lista vazia, 0 |
| `math.Mean`, `math.Median`, `math.Variance`, `math.StdDev` | média, mediana, variância e desvio padrão da população inteira |
| `math.Min(lista)`, `math.Max(lista)` | menor e maior número da lista |

- **Inteiros:** `Mod`, `Add`, `Sub`, `Scale`, `Dot`, `Cross`, `Transpose`,
  `MatMul`, `Det`, `Sum`, `Gcd`, `Lcm`, `Min` e `Max` devolvem inteiros quando
  só recebem inteiros. O que não cabe em 32 bits vira número com vírgula.
- **Ruído:** as mesmas coordenadas dão o mesmo valor em todos os sistemas, então
  um mapa feito num celular é igual no PC. Multiplique as coordenadas por um
  número pequeno (`math.Noise(x * 0.1, y * 0.1)`). Para outro mapa, some um
  número a elas ou use o `z`.
- **Curvas de `Ease`:** `linear`, e `in`, `out` ou `inOut` seguido de `Quad`,
  `Cubic`, `Sine`, `Expo`, `Back`, `Elastic` ou `Bounce`, como `"outBounce"`.
  Maiúsculas não importam. `Back` e `Elastic` passam um pouco de 0 ou de 1 no
  caminho.
- **Pontos** de `Bezier` e `Spline` são números ou vetores do mesmo tamanho.
- **Erros** de execução: texto ou `null` numa lista, tamanhos que não combinam,
  lista vazia, divisão por zero e curva desconhecida.
- **Em Lua:** `stone.math.Dot({1, 2}, {3, 4})`. Uma tabela vazia vale como lista vazia.

O exemplo `examples/ilha.ss` faz um mapa sem fim com `Fractal` e um título
animado com `Ease`.

### 14.3 Áudio (`audio`) [D]

Extensão do mindstone: `audio` **não existe no Stone Story**. Os sons são
feitos de números (frequências em Hz, notas ou os pontos da própria onda) ou
lidos de arquivos WAV.

```
var tiro = audio.Frequencies([1800, 900, 380], 0.03)
var musica = audio.Notes(["A3", "C4", 0, ["C4", "E4", "G4"]], 0.2, "lead")
musica.loop = true
?loc.begin
  musica.Play()
?key = primaryBegin
  tiro.Play()
```

| Uso | Resultado |
|---|---|
| `audio.Tone(onda, hz, seg)` | som de uma onda: `square`, `triangle`, `saw`, `sine` ou `noise` |
| `audio.Frequencies(lista, seg[, onda])` | cada número da lista toca por `seg` segundos naquela frequência; 0 é pausa. Onda padrão: `square` |
| `audio.Digits(digitos, base, seg[, onda])` | cada dígito vira `dígito × base` Hz: `audio.Digits(314, 100, 0.1)` toca 300, 100 e 400 Hz |
| `audio.Note(nota, seg[, timbre])` | uma nota eletrônica. A nota é um nome (`"A4"`, `"C#5"`, `"Bb3"`) ou o número MIDI (69 é o lá de 440 Hz) |
| `audio.Notes(lista, seg[, timbre])` | melodia: cada item é uma nota, `0` para pausa, uma lista de 1 a 8 notas para acorde ou `"-"`, que prolonga o item anterior |
| `audio.NoteHz(nota)` | a frequência da nota, para usar com `Frequencies` e `Tone` |
| `audio.AddSynth(nome, onda, ataque, queda, sustentacao, soltura)` | cria um timbre: tempos em segundos, sustentação de 0 a 1. O nome de um timbre pronto é erro |
| `audio.FromSamples(lista, taxa, bits)` | os números são a própria onda: 8 bits de 0 a 255, 16 de -32768 a 32767, 32 de -1 a 1. O que passa da faixa fica no limite dela. Taxa de 1000 a 192000 |
| `audio.Load(caminho)` | um WAV do projeto: 8, 16, 24 ou 32 bits, inteiro ou ponto flutuante, mono ou estéreo |
| `audio.Mix(lista)` | um som só, com cada item `[som, início]` ou `[som, início, duração]` na sua hora, em segundos |
| `audio.Files()` | os nomes dos sons gravados com `Save`, em ordem |
| `audio.Rename(de, para)`, `audio.Delete(nome)` | mudam o nome de um som gravado e o apagam. `false` se ele não existe, ou se `para` já existe |
| `audio.volume` | volume geral, de 0 a 1 |
| `audio.available` | `false` se não há saída de som |
| `audio.Stop()` | para tudo |

Um som tem:

| Membro | Significado |
|---|---|
| `Play()`, `Stop()` | `Play` de novo toca por cima; `Stop` para todas as vezes em que ele está tocando |
| `playing` | se está tocando |
| `volume` (0 a 1), `pan` (-1 esquerda a 1 direita), `pitch` (0.1 a 10), `loop` | mudam também o que já está tocando. `pitch` 2 toca duas vezes mais rápido e uma oitava acima |
| `length`, `rate`, `bits`, `channels` | segundos, pontos por segundo, 8/16/32, 1 ou 2 |
| `Convert(bits[, taxa])` | um som novo, em 8, 16 ou 32 bits |
| `Samples()` | os números da onda, na faixa de `bits`; em estéreo, esquerda e direita alternadas |
| `Save(nome)` | grava um WAV na pasta de dados do jogo; `Load` também procura lá. O nome termina em `.wav` e não tem pastas |
| `Export(nome)` | pede ao sistema que o jogador escolha onde salvar o WAV; `false` se não há essa tela |

- **Timbres:** `chip` (padrão, som de console antigo), `lead` (duas serras
  levemente desafinadas), `bass` (quadrada com uma oitava abaixo), `pluck`
  (serra que abafa rápido), `pad` (entrada lenta) e `bell` (metálico). São
  eletrônicos: nenhum imita um instrumento.
- **Notas:** de C0 a B8 (12 a 119), com A4 em 440 Hz. `Notes` dura
  exatamente `seg` × itens, para o `loop` não perder o ritmo.
- **Dígitos:** `Digits` aceita inteiro ou texto; o texto mantém zeros à
  esquerda e números longos. Um caractere que não é dígito é erro.
- **Limites:** frequências de 0 a 22050 Hz; até 60 segundos por som gerado e
  16 milhões de pontos por som (64 MB de memória): uns 3 minutos em estéreo
  ou 6 em mono, a 44100 Hz. Os sons gerados têm 16 bits, 44100 Hz e um canal.
- **`Mix`:** é o que o mixer tocaria, sem o volume geral, com o `volume`, o
  `pan`, o `pitch` e o `loop` que cada som tem na hora da chamada. Os tempos são
  arredondados para 2 ms, e um som cortado some nos 2 ms seguintes, sem estalo.
  Um som em `loop` precisa da duração. Até 180 segundos. Sai em 16 bits, com um
  canal se os dois lados são iguais.
- **`Export`:** Android (o seletor de arquivos do sistema, sem permissão
  nenhuma), janela e web, onde o arquivo é baixado. No terminal, num palco e no
  `--frames` sem janela, `false`. O script não sabe onde o arquivo foi salvo nem
  se o jogador desistiu. Um pedido por frame: vale o último.
- **Mixer:** 44100 Hz, estéreo, 32 sons ao mesmo tempo. Com os 32 ocupados,
  sai o mais antigo que não está em `loop`; se todos estão, o novo não toca.
  No Android, sai na taxa do próprio aparelho, com o menor atraso que ele aceita.
- **Arquivos:** `Load` procura nas mesmas pastas do `import`, depois nos sons
  salvos. Um caminho absoluto, com `..` ou que saia do projeto por um atalho
  é erro. Scripts soltos, fora de um projeto, salvam separados pela pasta do script.
- **Jogos gerados:** `mindstone build` leva os WAV citados em
  `audio.Load("…")`, em StoneScript e em Lua, e avisa quando o caminho é
  calculado, o arquivo falta ou fica fora do projeto.
- **Em Lua:** `stone.audio.Tone("sine", 440, 1):Play()`.

| Onde | Som |
|---|---|
| Android | Tem. Pausa quando o jogo sai da tela |
| Janela e terminal no Windows, macOS e Linux | Tem, pela placa de som do sistema |
| Web | Tem, depois do primeiro clique, toque ou tecla: regra dos navegadores |
| Console, e o mindstone compilado sem janela | Não tem; `audio.available` é `false` |

A saída só abre quando o jogo toca o primeiro som. Sem ela, tudo roda igual,
mudo, e os sons terminam no tempo certo. `--frames N --audio ARQ` grava num
WAV o que o jogo tocaria. O exemplo `examples/sons.ss` é uma mesa de efeitos
e uma música nos seis timbres, e `examples/piano.ss` grava o que se toca nele
em WAV, organiza e exporta as gravações e copia a música como código.

### 14.4 Imagens (`image`) [D]

Extensão do mindstone: `image` **não existe no Stone Story**. `image.New(texto)`
cria uma imagem do texto que `mindstone image` escreve; erro no texto para o
script, com a linha.

| Uso | Resultado |
|---|---|
| `imagem.Draw(x, y[, quadro])` | desenha o quadro (padrão: 0). Qualquer inteiro serve: vale o resto da divisão pelo número de quadros. Fora da tela é cortado |
| `imagem.w`, `imagem.h` | tamanho em caracteres |
| `imagem.frames` | número de quadros |

- **Bloco:** cada caractere tem 2×4 pontos em duas cores. Os bits seguem a
  numeração do braille: 1, 2 e 3 descem a coluna da esquerda, 4, 5 e 6 a da
  direita, e 7 e 8 são a última linha.
- **Texto:** `LARGURA ALTURA QUADROS`; uma linha de cores `#rrggbb` seguidas; e,
  por linha de cada quadro, três: caracteres braille (U+2800 a U+28FF), a cor dos
  pontos e a do fundo, uma letra por caractere (`A-Z`, `a-z`, `0-9`, `*`, na ordem
  das cores; `.` é transparente). `=` no lugar das três repete a linha do quadro
  anterior. Limites: 63 cores, 500×500 caracteres, 1 milhão de blocos ao todo.
- **Camada:** a de `draw.Bg` e `draw.Box`. Um bloco com fundo cobre o que havia
  na célula; sem fundo, muda só os pontos; vazio, não muda nada.
- **Na tela:** a janela, a web e o Android pintam os pontos como quadrados que
  enchem a célula. O terminal, `--frames` e `draw.GetSymbol` usam o braille.
- **Conversão** (`mindstone image` e a IDE Android): cada bloco usa a divisão dos
  8 pontos em dois grupos com o menor erro, cada um com sua cor média, e o fundo é
  o grupo maior. Com mais cores que o limite, a paleta é reduzida para a imagem
  toda. Um ponto com menos de metade de opacidade é transparente; um bloco com
  algum assim tem uma cor só, a de um dos seus pontos.

### 14.5 JSON (`json`) [D]

Extensão do mindstone: `json` **não existe no Stone Story**.

| Uso | Resultado |
|---|---|
| `json.Parse(texto)` | o valor do texto. Texto inválido é erro, com a linha e a coluna |
| `json.Text(valor)` | o valor como JSON, numa linha |
| `json.Object()` | um objeto vazio |

- **Objeto:** `o.nome` lê (erro se não existir) e `o.nome = v` cria ou troca.
  `o.Get(nome[, padrão])`, `o.Set(nome, valor)`, `o.Has(nome)` e `o.Keys()`, na
  ordem do texto. Nomes diferenciam maiúsculas. Num nome repetido vale o último
  valor. No Lua (`stone.json`), um nome ausente é `nil`.
- **Leitura:** a gramática do JSON, sem extensões; um BOM no começo é ignorado.
  Um inteiro que não cabe em 32 bits vira decimal. Metade de um par substituto
  sozinha vira U+FFFD.
- **Escrita:** números, textos, booleanos, `null`, listas, objetos e tabelas do
  Lua (vazia: `[]`). Um decimal usa os dígitos necessários para voltar igual.
  Infinito, funções e outros objetos são erro.
- **Limite:** 64 níveis, na leitura e na escrita.

### 14.6 Rede (`http`) [D]

Extensão do mindstone: `http` **não existe no Stone Story**. Os pedidos saem no
fim do quadro, e as respostas chegam no começo de um quadro.

| Uso | Resultado |
|---|---|
| `http.Get(url[, cabeçalhos])` | um pedido `GET` |
| `http.Post(url, corpo[, cabeçalhos])` | um pedido `POST` |
| `http.Request(método, url[, corpo[, cabeçalhos]])` | `GET`, `HEAD`, `POST`, `PUT`, `PATCH` ou `DELETE`. `GET` e `HEAD` não têm corpo |
| `http.Download(url, nome[, cabeçalhos])` | um `GET` cuja resposta, com status 200 a 299, vira um arquivo |
| `http.Encode(texto)` | cada byte fora de `A-Z a-z 0-9 - _ . ~` como `%XX` |
| `http.available` | se há rede; num palco da `ui` é `false`, e os pedidos terminam com `error` |

- **Pedido:** `done`, `ok`, `status`, `text`, `error`, `Header(nome)`, `Json()` e
  `Cancel()`. Nomes de cabeçalho não diferenciam maiúsculas, e um repetido junta
  os valores com `, `. `Json()` de uma resposta que não é JSON devolve `null` e
  preenche `error`. Um pedido cancelado termina com `error` igual a `cancelado`.
- **Endereço:** `https://`, com nome de site, até 2000 caracteres, sem usuário,
  espaço, aspas, `\` ou acento. Endereço, método ou cabeçalho ruim é erro de
  execução; falha de rede não é, e aparece em `error`.
- **Cabeçalhos:** uma lista de nomes e valores alternados, um objeto do JSON ou uma
  tabela do Lua, só com ASCII. `Host`, `Content-Length`, `Transfer-Encoding` e
  `Connection` são recusados. `User-Agent` é `mindstone`, se o script não disser
  outro; no navegador é o dele.
- **Corpo:** um texto vai como está, com `Content-Type: text/plain; charset=utf-8`;
  outro valor vai como JSON, com `application/json`. O script pode dizer outro tipo.
- **Limites:** 8 pedidos ao mesmo tempo e os outros em fila; 30 s cada; resposta
  de até 16 MB; até 5 redirecionamentos, só para `https`. `Authorization` não segue
  para outro site.
- **Arquivos:** ficam em `downloads`, na pasta de dados do jogo, com a regra de
  nomes de `som.Save`. `file.Read`, `file.Exists` e `audio.Load` procuram lá
  depois dos arquivos do jogo. O arquivo só é trocado quando a resposta chega
  inteira.
- **Sair do jogo** cancela todos os pedidos.

### 14.7 Arquivos (`file`) [D]

Extensão do mindstone: `file` **não existe no Stone Story**. Ele trabalha numa
pasta só, a pasta do programa.

- **A pasta:** a que `--files PASTA` diz. Sem essa opção, `files` na pasta de dados
  do jogo: cada projeto e cada jogo gerado tem a sua, e scripts soltos têm uma por
  pasta em que estão. Com `--no-storage` e sem `--files`, não há pasta: gravar é
  erro, e as listas são vazias. Num palco da `ui` também não.
- **Caminhos:** relativos, com `/`. São erro de execução: vazio, absoluto, `\`, `:`,
  caractere de controle, uma parte só de pontos e espaços (como `..`) e um atalho
  que leva para fora da pasta.

| Uso | Resultado |
|---|---|
| `file.Read(caminho)` | o texto, sem os `\r`, ou `null` se não existe. Mais de 16 MB é erro |
| `file.Exists(caminho)` | se é um arquivo |
| `file.Size(caminho)` | os bytes; erro se não existe |
| `file.Write(caminho, valor)` | grava o texto do valor. O arquivo antigo só é trocado quando o novo está inteiro |
| `file.Append(caminho, valor)` | acrescenta no fim |
| `file.List([pasta])` | os nomes em ordem, pastas com `/` no fim; vazia se a pasta não existe. Nomes que as outras funções recusam ficam de fora |
| `file.IsFolder(caminho)`, `file.MakeFolder(caminho)` | se é uma pasta; cria a pasta e as de cima |
| `file.Copy(de, para)`, `file.Move(de, para)` | `false` se `de` não existe, se `para` existe ou se uma pasta iria para dentro dela mesma |
| `file.Delete(caminho[, tudo])` | `false` se não existe ou se é uma pasta com conteúdo e `tudo` não é verdadeiro |
| `file.Modified(caminho)` | `"AAAA-MM-DD HH:MM:SS"`, na hora local; erro se não existe na pasta |
| `file.Export(caminho)` | como `som.Export` (seção 14.3), com qualquer arquivo |

- **Onde se lê:** `Read`, `Exists`, `Size`, `Copy` (`de`) e `Export` procuram um
  arquivo na pasta do programa, depois nas pastas do `import` (seção 10) ou no
  pacote do jogo, e depois em `downloads` (seção 14.6). As outras funções só veem a
  pasta do programa.
- **Gravar** cria as pastas que faltam e dá erro de execução se não consegue.
- **Atalhos:** `Delete` e `Move` agem no atalho, e não no que ele aponta. A cópia de
  uma pasta leva os atalhos como atalhos.
- O Lua tem as bibliotecas `io` e `os` (seção 14.1), que não têm esses limites.

---

## 15. Runtime de terminal (`mindstone`)

O programa `mindstone` roda scripts no terminal. Esta seção descreve o host;
nada aqui muda a linguagem.

Com `--text`, o script é um **programa sem tela** [D]: roda um quadro e termina, ou
roda até chegarem as respostas de `http` que pediu. Cada `>` é uma linha na saída;
as formas com posição e cor (seção 9.3) escrevem só o texto, e `>(` não escreve
nada. Erros de execução vão para a saída de erro, com código de saída 1.

### 15.1 `config`

Objeto global com as configurações do jogo. As mudanças valem a partir do
frame seguinte; um script normalmente as define no topo.

| Propriedade | Padrão | Valores |
|---|---|---|
| `config.width` | 80 | 10 a 400 colunas |
| `config.height` | 24 | 5 a 200 linhas |
| `config.orientation` | `"horizontal"` | `"horizontal"` ou `"vertical"`. No terminal fica só registrada; será usada pela versão para celular. |
| `config.fps` | 30 | 1 a 240 |
| `config.title` | nome do arquivo | qualquer texto; vira o título da janela do terminal |
| `config.background` | `""` | uma cor, ou `""` para o fundo padrão do terminal |
| `config.border` | `true` | desenha uma moldura em volta da tela, se couber |
| `config.fit` | `false` | `true` faz `width` e `height` seguirem o tamanho do terminal, da janela ou da página. Não implementado no Android |
| `config.zoom` | 1 | 1 a 4; com `fit`, o tamanho das letras na janela e na página |

Um valor fora da faixa é erro de execução. `screen.w` e `screen.h` acompanham
`config.width` e `config.height`.

### 15.2 Desenho

- A tela é refeita a cada frame: tudo o que o script desenha vale só para
  aquele frame.
- `draw.Bg` e `draw.Box` desenham primeiro; os prints ficam sempre por cima,
  como no jogo. [M]
- `` >`X,Y `` é relativo ao canto superior esquerdo, e `>cX,Y` ao centro. Fora
  do jogo não existe jogador nem inimigo, então `>o`, `>h` e `>f` também usam o
  centro da tela. `>(rosto` não desenha nada. [D]
- Prints simples (`>texto`) são empilhados a partir do canto superior
  esquerdo, uma linha por print. [D]
- `draw.GetSymbol` lê a tela como ela apareceu no frame anterior. [D]
- Os estilos de `draw.Box` (1 a 8) são conjuntos de bordas nossos. Estilo
  negativo deixa o centro transparente. [M]/[D]

### 15.3 Teclado

| Ação | Teclas |
|---|---|
| `left`, `right`, `up`, `down` | setas ou A, D, W, S |
| `primary` | Enter ou Espaço |
| `back` | X |
| `ability1`, `ability2` | Q, E |
| `bumpL`, `bumpR` | Z, C |
| sair | Esc ou Ctrl+C |

No Android, as mesmas ações vêm do teclado físico e do controle: direcional e
analógico esquerdo para as direções, e A/B/X/Y (no DualShock, ✕/○/□/△) e L1/R1
para `primary`, `back`, `ability1`, `ability2`, `bumpL` e `bumpR`.

`key` vale o estado de todas as ações ativas, separadas por espaço, como
`"leftBegin up"`. Com a regra de comparação "contém" (seção 5.4), `?key =
leftBegin` e `?key = begin` funcionam como no jogo.

Terminais comuns não avisam quando uma tecla é solta. Nos que implementam o
protocolo de teclado do kitty (kitty, WezTerm, foot, Ghostty), o `mindstone`
pede esse protocolo e recebe as solturas exatas. No Windows (Windows
Terminal e o console clássico) as teclas são lidas como eventos do console,
que também trazem as solturas exatas. Nos outros, a soltura é estimada pelo
ritmo da repetição automática:

- uma tecla é considerada solta quando a repetição para (0,12 s sem
  repetição, ou 0,6 s antes de a repetição começar);
- um segundo toque em menos de 0,25 s é um toque novo, e não repetição.

Toques repetidos entre 0,25 s e o início da repetição automática podem ser
lidos como tecla segurada.

### 15.4 Outros globais

| Global | No terminal |
|---|---|
| `time`, `totaltime` | frames desde o início |
| `time.year` … `time.second`, `utc.*` | relógio do sistema |
| `time.FormatDigital`, `time.FormatCasual` | frames formatados como tempo (30 frames = 1 s) |
| `time` guardado numa variável, argumento ou lista | o número daquele frame, não o objeto: depois de `var t = time`, `time - t` cresce. O mesmo vale para `key` [D] |
| `rng`, `rngf` | aleatórios; `--seed` fixa a sequência |
| `loc.begin` | verdadeiro só no primeiro frame |
| `loc.Leave()` | encerra o programa |
| `loc.name`, `loc.id` | `config.title` |
| `sys.os`, `sys.isPC`, `sys.isMobile` | o sistema (`"Linux"`, `"macOS"`…), `true`, `false`. No app Android: `"Android"`, `false`, `true` |
| `sys.args` [D] | lista de textos: as palavras depois do script na linha de comando, e tudo o que vem depois de `--`. Vazia num palco da `ui` |
| `sys.Copy(texto)` [D] | copia o texto para a área de transferência. Devolve `false` se quem roda o jogo não tem uma, como em `--frames`. No terminal usa a sequência OSC 52, que alguns terminais ignoram |
| `sys.ReadLine([pergunta])` [D] | num programa sem tela, escreve a pergunta e espera uma linha da entrada, que devolve sem o fim de linha. `null` se a entrada acabou; fora de `--text`, `null` sem esperar |
| `input.x`, `input.y` | célula do ponteiro: onde o mouse está (seção 15.8) ou onde um dedo tocou por último (seção 15.7); `-1` antes do primeiro evento |

Os comandos `equip`, `loadout`, `activate`, `brew`, `play`, `disable` e
`enable` são aceitos e ignorados. No console, eles aparecem na tela como
`<equip …>`.

### 15.5 Erros

Um erro de execução interrompe o frame, aparece na barra de status e é
listado uma vez ao sair. No modo `--frames`, os erros vão para a saída de erro,
e o código de saída é 1.

### 15.6 Teclado e controle (extensão do mindstone)

Estes dois globais **não existem no Stone Story**; scripts que os usam só rodam
no `mindstone`. Eles dão acesso direto ao teclado físico e aos controles, além
das dez ações do `key`. [D]

**Teclado**

| Uso | Valor |
|---|---|
| `keyboard.Down(nome)` | `true` enquanto a tecla está apertada |
| `keyboard.Pressed(nome)` | `true` só no frame em que a tecla desceu |
| `keyboard.Released(nome)` | `true` só no frame em que a tecla subiu |
| `keyboard.Held()` | array com os nomes das teclas apertadas, em ordem alfabética |
| `keyboard.text` | o texto digitado neste frame, com acentos e maiúsculas |

Nomes de teclas (sem diferença de maiúsculas): letras `a`…`z`, dígitos `0`…`9`,
`space`, `enter`, `tab`, `backspace`, `delete`, `escape`, `up`, `down`, `left`,
`right`, `shift`, `ctrl`, `alt`, `f1`…`f12`, `home`, `end`, `pageup`,
`pagedown`, `insert`, `numpad0`…`numpad9`, e para pontuação `minus`, `equals`,
`comma`, `period`, `slash`, `semicolon`, `apostrophe`, `grave`, `leftbracket`,
`rightbracket`, `backslash`. O próprio caractere também vale: `keyboard.Down("-")`
é o mesmo que `keyboard.Down(minus)`. Aliases: `esc`, `return`, `del`, `pgup`,
`pgdn`, `control`.

Um toque mais curto que um frame aparece como `Pressed` e `Released` no mesmo
frame. Esc sai do jogo e não chega ao script.

**Controle**

| Uso | Valor |
|---|---|
| `gamepad.Down(botão[, i])` | `true` enquanto o botão está apertado |
| `gamepad.Pressed(botão[, i])`, `gamepad.Released(botão[, i])` | só no frame em que mudou |
| `gamepad.Held([i])` | array com os botões apertados |
| `gamepad.lx`, `ly`, `rx`, `ry` | analógicos, de -1 a 1 (y positivo é para baixo) |
| `gamepad.l2`, `r2` | gatilhos, de 0 a 1 |
| `gamepad.Axis(eixo[, i])` | os mesmos eixos de qualquer controle |
| `gamepad.connected`, `gamepad.name`, `gamepad.count` | o primeiro controle, e quantos há |
| `gamepad.IsConnected(i)`, `gamepad.Name(i)` | o controle `i` |

O índice `i` vai de 0 a 3 e é opcional (padrão 0). Os controles recebem os
índices na ordem em que são conectados.

Botões, no layout genérico e com os nomes do DualShock/DualSense:

| Genérico | DualShock 4 | Outros nomes |
|---|---|---|
| `a` | `cross` | |
| `b` | `circle` | |
| `x` | `square` | |
| `y` | `triangle` | |
| `l1`, `r1` | | `lb`, `rb` |
| `l2`, `r2` | | `lt`, `rt` (também são eixos) |
| `l3`, `r3` | | `ls`, `rs` |
| `start` | `options` | `menu` |
| `select` | `share`, `create` | `view` |
| `home` | `ps` | `guide`, `mode` |
| `up`, `down`, `left`, `right` | direcional | |

O botão PS/Home sai do jogo e não chega ao script.

No terminal, o `keyboard` funciona com a mesma regra de soltura estimada da
seção 15.3, e não há controles (`gamepad.connected` é `false`).

### 15.7 Toque na tela (extensão do mindstone)

O global `touch` **não existe no Stone Story**. Ele lê a tela de toque do app
Android, com vários dedos ao mesmo tempo. O app não desenha controles: cada
script decide o que um toque faz. [D]

Cada dedo recebe um **número de 0 a 9** quando toca a tela e fica com ele até
sair. O primeiro dedo é o 0; um dedo novo pega o menor número livre.
Posições são células da tela (coluna e linha); um dedo que sai da grade conta
como a borda mais próxima.

| Uso | Valor |
|---|---|
| `touch.Down([i])` | `true` enquanto algum dedo (ou o dedo `i`) está na tela |
| `touch.Pressed([i])` | `true` só no frame em que o dedo tocou |
| `touch.Released([i])` | `true` só no frame em que o dedo saiu |
| `touch.x`, `touch.y` | posição do primeiro dedo na tela; sem dedos, a do último toque; `-1` se nunca houve toque |
| `touch.count` | quantos dedos estão na tela |
| `touch.X(i)`, `touch.Y(i)` | posição atual (ou a última) do dedo `i`, ou `-1` |
| `touch.StartX(i)`, `touch.StartY(i)` | onde o dedo `i` tocou, útil para analógicos virtuais |
| `touch.In(x, y, w, h)` | algum dedo está agora dentro do retângulo |
| `touch.PressedIn(x, y, w, h)` | algum dedo tocou neste frame dentro do retângulo, útil para botões |

Um toque mais curto que um frame aparece como `Pressed` e `Released` no mesmo
frame. Quando o app perde o foco, todos os dedos são soltos. `input.x` e
`input.y` acompanham o último toque, como o ponteiro do mouse no jogo.

No terminal, o botão esquerdo do mouse faz o papel do dedo 0 (seção 15.8),
para que jogos feitos para toque funcionem com mouse.

### 15.8 Mouse (extensão do mindstone)

O global `mouse` **não existe no Stone Story**. No terminal, o `mindstone`
pede ao terminal os relatórios de mouse no formato SGR (modos 1003 e 1006 do
xterm), que funcionam no xterm, GNOME Terminal, Konsole, kitty, WezTerm,
Alacritty, foot, iTerm2 e no tmux com `set -g mouse on`. No Windows, o mouse
vem dos eventos do console, no Windows Terminal e no console clássico.
Enquanto o jogo roda, o terminal não seleciona texto com o mouse; na maioria
deles, segurar Shift seleciona mesmo assim.

| Uso | Valor |
|---|---|
| `mouse.x`, `mouse.y` | célula sob o ponteiro, ou `-1` antes do primeiro movimento. Fora da tela do jogo, conta a borda mais próxima |
| `mouse.Down([botão])` | `true` enquanto o botão está apertado |
| `mouse.Pressed([botão])`, `mouse.Released([botão])` | só no frame em que mudou |
| `mouse.wheel` | quanto a roda girou neste frame: positivo para cima (para longe de você), negativo para baixo |
| `mouse.In(x, y, w, h)` | o ponteiro está dentro do retângulo |
| `mouse.present` | `true` depois do primeiro evento de mouse |

Os botões são `left` (padrão), `right` e `middle`. O botão esquerdo também
move o dedo 0 do `touch`, e `input.x`/`input.y` seguem o ponteiro.

No app Android, um mouse USB ou Bluetooth funciona igual: o ponteiro sem
clique, a roda e os três botões chegam ao `mouse`, e o botão principal também
é o dedo 0 do `touch`. O clique com o botão direito fica com o script e não
volta para a tela anterior.

### 15.9 Jogos empacotados (`mindstone build`)

`mindstone build jogo.ss` gera um executável com o jogo dentro. O arquivo é
uma cópia do runtime (`mindstone`) sem nenhuma mudança, seguida de um pacote
com os scripts:

```
[runtime][pacote][tamanho do pacote: u64][assinatura de 8 bytes "MSBUNDL1"]

pacote = "MSPK", versão (u32 = 1), quantidade (u32), e para cada entrada:
         tamanho do nome (u32), nome, tamanho do conteúdo (u32), conteúdo
```

Os números são little endian. A entrada `.mindstone` guarda `name=` (nome do
jogo), `main=` (script principal) e `mode=` (`window` ou `terminal`, como o
jogo abre; ausente = `window`), uma por linha. As outras entradas são os
scripts, com o caminho relativo à pasta do script principal.

- **O que entra:** o script principal e, recursivamente, todo script citado
  por `import` ou `new`. Como esses caminhos são sempre literais, a lista é
  completa. Cada nome é procurado na mesma ordem da seção 10: a pasta do
  script que importa, a pasta do principal, a subpasta `Stonescript` dela e
  as pastas `-I`. O arquivo entra no pacote com o caminho relativo à pasta
  onde foi achado (as pastas `-I` contam como a raiz), então a busca dentro
  do pacote acha o mesmo arquivo. Um nome não encontrado só gera aviso.
- **Arquivos de texto:** os citados em `file.Read("…")` e `file.Exists("…")`
  vão sozinhos, em StoneScript e em Lua. O build avisa quando um `file.Read`
  cita um arquivo que falta ou calcula o caminho sem que nada tenha sido
  pedido. `--add CAMINHO` e a linha `add = A, B` do `project.cfg` levam
  arquivos ou pastas inteiras, com o caminho que `file.Read` usa, achado nas
  mesmas pastas. Arquivos ocultos e atalhos para fora ficam de fora.
- **Ao abrir:** o runtime lê o fim do próprio executável (ou, num app de
  macOS, o arquivo `Contents/Resources/game.msb`, no mesmo formato sem o
  runtime na frente). Se a assinatura estiver lá, roda o jogo em vez do console, e `import`/`new` procuram só
  dentro do pacote. O jogo aceita só opções de execução (`--frames`,
  `--press`, `--seed`, `--width`, `--height`, `--fps`, `--storage`,
  `--no-storage`, `--window`, `--terminal`, `--screenshot`, `--audio`, `--text`,
  `--files`); as outras palavras vão para `sys.args`. O `storage` fica em
  `$XDG_DATA_HOME/mindstone/games/NOME/` (ou
  `~/.local/share/mindstone/games/NOME/`); no Windows, em
  `%LOCALAPPDATA%\mindstone\games\NOME\`.
- **Outros sistemas:** como nada é compilado, `--runtime` aceita o
  `mindstone` de outro sistema e gera o jogo para ele. Para Windows, o
  arquivo gerado sempre termina em `.exe`. O runtime precisa
  conter o texto `mindstone-bundle-runtime-v1`; os anteriores a esta função
  são recusados, porque abririam o console em vez do jogo. Um runtime sem
  o texto `mindstone-window-runtime-v1` (compilado com `MINDSTONE_WINDOW=OFF`)
  só gera aviso: o jogo abre no terminal.
- **App de macOS:** para um runtime de macOS (ou com `--app`), sem
  `--terminal`, o build gera `Nome.app/Contents/` com `Info.plist`,
  `MacOS/Nome` (o runtime sem mudança, então a assinatura de código dele
  continua válida) e `Resources/game.msb` (o pacote).
- **App de Android:** se o runtime é um APK (ZIP com `AndroidManifest.xml`),
  o build gera outro APK. O APK do MindStone traz em
  `assets/mindstone-game.apk` um app só com a tela de jogo, e é esse que vira
  o jogo. Um APK de até a versão 0.1.0.59, sem ele mas com a entrada
  `assets/mindstone-runtime.txt`, vira o jogo inteiro. Um jogo já gerado não
  serve de runtime. O APK novo é esse app com:
  - `assets/game.msb`: o pacote, no mesmo formato do `.app`. O `storage` fica
    na pasta privada do app.
  - `lib/ABI/libmindstone_jni.so`: um motor por processador. O app traz dois,
    e o que tem Lua (`libmindstone_lua.so`) só entra, com o nome do outro, se
    a palavra `lua`, em maiúsculas ou minúsculas, aparecer em algum script do
    jogo, fora de linhas que começam com `//`.
  - Os processadores da linha `processors` do `project.cfg` da pasta do
    projeto: `arm64` (`arm64-v8a`), `arm` (`armeabi-v7a`) ou os dois, separados
    por vírgula. Sem a linha, todos os do runtime.
  - `assets/mindstone-engine.txt`: `lua = ARQUIVO:LINHA`, onde a Lua é usada
    primeiro (vazio se não for), `processors = arm64, arm` e, num jogo que usa
    `http`, `network = ARQUIVO:LINHA`.
  - A permissão `INTERNET` só fica nos jogos que usam `http` em algum script, em
    StoneScript ou em Lua, fora de comentários e de textos.
  - `AndroidManifest.xml` (XML binário) com textos novos no fim da tabela de
    textos: o `package` (padrão `io.github.mindstone.game.NOME`, o nome em
    minúsculas, sem acentos, com `_` no lugar do resto), o `android:label` do
    `<application>` (o nome do jogo) e, se pedidos, `versionCode` e
    `versionName`. Permissões e `authorities` com o pacote antigo como prefixo
    passam para o novo.
  - Sem a assinatura antiga (`META-INF/MANIFEST.MF`, `*.SF`, `*.RSA`,
    `*.DSA`, `*.EC`). Os arquivos guardados sem compressão ficam alinhados
    (bibliotecas nativas em 16 KiB, o resto em 4 bytes) com o campo extra
    `0xd935`, como faz o `apksigner`.
  - Assinatura APK Signature Scheme v2, RSA PKCS#1 v1.5 com SHA-256. Por isso
    o runtime precisa de `minSdkVersion` 24 ou mais.

  A chave é um PEM com `PRIVATE KEY` (PKCS#8, ou `RSA PRIVATE KEY`) e
  `CERTIFICATE`. O certificado usado é o da chave, mesmo numa cadeia. Sem
  `--key`, vale `android-key.pem` na pasta de dados do `mindstone`, criada no
  primeiro uso: RSA de 2048 bits, certificado autoassinado `CN=mindstone`
  válido por 50 anos, arquivo legível só pelo dono.

- **Página web:** se o runtime é o `mindstone-web.html` (uma página que
  começa com `<!DOCTYPE html` e tem o comentário `mindstone-web-runtime-v1`
  no início), o build gera outra página: o pacote, em base64, vai dentro de
  `<script id="mindstone-game" type="application/octet-stream">`, e o nome
  do jogo vai no `<title>` e no `apple-mobile-web-app-title`. Veja a seção
  15.11.

### 15.10 Janela

Com `--window`, e por padrão nos jogos empacotados, o runtime abre uma janela
(SDL3) em vez de usar o terminal. A grade de caracteres é a mesma; muda só
onde ela aparece:

- **Desenho:** cada célula tem 8×16 pixels de uma fonte bitmap embutida (um
  recorte da GNU Unifont, licença OFL 1.1: latim, grego, cirílico, desenho de
  caixas, blocos, formas, setas, braile e símbolos). Caracteres fora dela
  aparecem como um retângulo vazado. A grade é ampliada por um fator inteiro
  sempre que cabe, centralizada, com a moldura e a linha de erro como no
  terminal. `config.background` pinta o fundo.
- **Entrada:** teclado com os eventos reais de soltar tecla, mouse (o botão
  esquerdo também é o dedo 0), toques na tela (dedos nos slots livres) e até
  4 controles pelo banco de mapeamentos do SDL, com os nomes da seção 15.6.
  Gatilhos valem também como botões `l2`/`r2`. O analógico esquerdo e o
  direcional acionam as ações de `key`, como no Android. Perder o foco solta
  tudo.
- **Sair:** fechar a janela, Esc, o botão home do controle ou `loc.Leave()`.
- **Sem display:** se a janela não abre (SSH, servidor), um jogo empacotado
  roda no terminal; com `--window` explícito, é um erro.
- **Testes:** `--window --frames N --screenshot ARQ.bmp` roda N frames o mais
  rápido possível e salva o último como imagem. Com
  `SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software` não precisa de display
  nem de GPU, em nenhum sistema.

---


### 15.11 Web

O runtime web é o interpretador compilado para WebAssembly (Emscripten) e
embutido, junto com a página que o mostra, num arquivo só:
`mindstone-web.html`. O jogo roda no navegador, sem servidor (abre também
por `file://`).

- **Desenho:** o mesmo da janela (seção 15.10), feito pelo WebAssembly numa
  imagem RGBA que a página mostra num `<canvas>`, ampliada pela mesma regra
  de escala.
- **Tempo:** a página chama um frame a cada `1/config.fps` segundos, no
  `requestAnimationFrame`, no máximo 4 por quadro da tela. Depois de uma
  pausa (aba em segundo plano), não tenta recuperar os frames perdidos.
- **Entrada:** teclado (`KeyboardEvent`; as ações de `key` usam a posição
  da tecla, `code`, então WASD funciona em qualquer layout), texto digitado,
  mouse (o botão esquerdo também é o dedo 0), toques (Pointer Events, nos
  slots livres) e até 4 controles pela Gamepad API, no layout padrão, com os
  nomes da seção 15.6. Ao perder o foco, tudo é solto. Esc não sai do jogo:
  chega ao script como a tecla `escape`.
- **Storage:** em `/storage/NOME/` num sistema de arquivos do Emscripten
  guardado no IndexedDB do navegador, gravado a cada 2 segundos de jogo e
  quando a página some. Sem IndexedDB, dura só a visita.
- **`sys`:** `sys.os` é `"Web"`; `sys.isMobile` é `true` quando a tela de
  toque é a entrada principal (`pointer: coarse`).
- **Fim:** quando o jogo pede para sair, a página mostra "Fim de jogo" e um
  botão para jogar de novo.
- **Sem jogo:** a página pede scripts do disco (ou arrastados para ela) e
  roda o `main.*` entre eles, ou o primeiro.
- **iPhone e iPad:** a página traz as metatags de app web (tela cheia ao ser
  adicionada à Tela de Início, ícone gerado com a inicial do nome).

### 15.12 Pacotes (`mindstone pkg`) [D]

- Um **índice** é um arquivo de texto com uma seção por versão:
  `[nome versão]`, seguida de `description`, `license`, `author`,
  `homepage`, `depends` (nomes, ou `nome@versão`, separados por vírgula) e
  dos arquivos. Os arquivos vêm em linhas `file = CAMINHO URL SHA256` ou numa
  linha `archive = URL SHA256` (um ZIP; a pasta única do topo, como a dos ZIPs
  do GitHub, é descartada), com `path = PASTA` opcional para usar só uma pasta
  do ZIP. A primeira linha pode ser `format = 1`. Chaves desconhecidas são
  ignoradas.
- URLs relativas são relativas ao índice. Só `https://`, caminhos locais e
  `file://` são aceitos. O SHA-256 de cada download é conferido; um arquivo
  diferente cancela a instalação.
- Nomes de pacote: minúsculas, dígitos, `_` e `-`, começando por letra.
  Versões: números separados por ponto, com sufixo opcional (`1.0.0-beta`),
  comparadas parte por parte. Sem versão, vale a mais nova que não tenha
  sufixo.
- O pacote vai para `packages/NOME/` (ou para a pasta global com `-g`), com
  um arquivo `.package` que guarda nome, versão e dependências. Caminhos com
  `..`, absolutos ou com `\` são recusados.
- `packages.cfg` na pasta do projeto lista os pacotes pedidos, um
  `nome@versão` por linha; `mindstone pkg install` sem nomes instala todos.
- O índice padrão é `registry/index.txt` deste repositório; `--index URL` ou a
  variável `MINDSTONE_INDEX` trocam o índice.
- `mindstone build` inclui no jogo os arquivos de pacotes que o script
  importa, então o jogo pronto não precisa da pasta `packages/`.

### 15.13 Interface (`ui`)

A `ui` segue a do manual oficial (`Panel`, `Text`, `Button`, `Anim`, `Canvas`,
`AddStyle`, `anchor`/`dock`) [M] e acrescenta `Scroll`, `Table`, `List`,
`Tabs`, `Input` e `Stage`. [D] Cada membro está em
[`manual/referencia-ui.md`](manual/referencia-ui.md). Decisões: [D]

- **Ordem:** a cada frame, a entrada vai para a `ui` e as funções de aviso são
  chamadas antes do script; depois do script, a árvore é desenhada acima do
  `draw` e abaixo dos prints.
- **Avisos:** uma função que declara menos parâmetros recebe só os primeiros.
  Um erro nela é um erro de execução comum.
- **Marcas de texto:** além de `[color=#rrggbb]`, valem `[bg=#cor]`,
  `[link=destino]` e `[raw=N]` (os N caracteres seguintes são literais).
- **Toque:** arrastar mais que uma célula rola em vez de clicar.
- **Foco:** um campo ou palco clicado recebe o teclado; Esc o solta. `keyboard`
  e `key` do script de fora continuam recebendo tudo: use `ui.typing`. Num
  celular, o foco num campo abre o teclado da tela.
- **Palcos:** `ui.AddStage(código)` roda outro script num runtime próprio, com
  `storage` em memória e as mesmas pastas de `import` e `file`. Ele começa
  quando aparece pela primeira vez e só anda enquanto está visível. A tela dele
  tem o tamanho do palco, mesmo menor que o mínimo de `config` (10 × 5). No
  máximo 3 níveis.

### 15.14 Página (`web`) [D]

- `web.available` é `true` só no runtime web. Fora dele, as funções devolvem
  `false`.
- `web.path` é o que vem depois do `#` no endereço. Atribuir cria uma entrada no
  histórico; Voltar e Avançar mudam o valor.
- `web.language` é o idioma do navegador (`navigator.language`), como `"pt-BR"`;
  fora dele, `""`.
- `web.Open(url)` abre outra aba. Só `http`, `https` e `mailto`; o resto é erro
  de execução.
- `web.Copy(texto)` copia para a área de transferência.

## 16. Estado atual da implementação

| Parte | Estado |
|---|---|
| Linhas lógicas, lexer e parser (seções 2 a 4, 8, 9.1, 10) | Implementado |
| Interpretador (seções 5 a 11) | Implementado |
| Biblioteca padrão (seção 14) | Implementada |
| Runtime de terminal e console (seção 15) | Implementado |
| Teclado e controle (seção 15.6) | Implementado (controle só no Android) |
| Toque na tela (seção 15.7) | Implementado no Android |
| Mouse (seção 15.8) | Implementado no terminal e no Android |
| Jogos empacotados (seção 15.9) | Implementado (Linux, macOS com `.app`, Windows, Android com APK assinado, web) |
| Janela (seção 15.10) | Implementado com SDL3 (Linux, macOS, Windows) |
| Web (seção 15.11) | Implementado (WebAssembly, uma página HTML) |
| Matemática avançada (seção 14.2) | Implementado (terminal, janela, Android e web) |
| Áudio (seção 14.3) | Implementado (terminal, janela, Android e web) |
| Imagens (seção 14.4) | Implementado (terminal, janela, Android e web) |
| Lua embutido (seção 14.1) | Implementado (terminal, janela, Android e web) |
| Pacotes (seção 15.12) | Implementado (`mindstone pkg` no PC e no terminal do app Android) |
| `ui` (seção 15.13) | Implementada, com componentes a mais |
| `web`, `file` (seções 15.14 e 14) | Implementados |
| Namespaces do jogo, simulação de combate (seção 13) | Não iniciado |

O parser foi testado contra todos os exemplos de código do manual oficial e do
site complementar. Todos passam, exceto um exemplo do manual oficial que tem um
erro de digitação (falta o `>` de um print, na seção de UI sobre
`absoluteX`/`absoluteY`).
