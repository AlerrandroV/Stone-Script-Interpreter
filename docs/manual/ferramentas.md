# Ferramentas e arquivos

<!-- arte: ferramentas 7 -->

O StoneScript também serve para programas que não são jogos: um script pode
receber argumentos, escrever a resposta no terminal e cuidar de arquivos.

## Argumentos

As palavras depois do nome do script chegam em `sys.args`, uma lista de textos:

```sh
mindstone --text soma.ss 20 22
```

```stonescript trecho
// soma.ss
var total = 0
for a : sys.args
  total = total + int.Parse(a)
>@total@
```

- Sem argumentos, a lista é vazia. `sys.args.Count()` diz quantos vieram.
- Um argumento com espaço vai entre aspas: `"Ana Maria"`.
- As opções do `mindstone` valem também depois do nome do script. Para mandar ao
  script algo que começa com `-`, escreva `--` antes: `soma.ss -- -5 3`.
- Jogos gerados com [`build`](distribuir.md) recebem argumentos do mesmo jeito.

## Programas sem tela

Com `--text`, o script roda **uma vez** e termina. Cada `>` vira uma linha no
terminal, e posições e cores são ignoradas: ``>`1,1,#red,oi`` escreve `oi`.

- Se há pedidos de [rede](rede.md), o script continua rodando, quadro a quadro,
  até as respostas chegarem. `loc.Leave()` termina antes.
- Um erro de execução vai para a saída de erro, e o código de saída é 1.
- A saída pode ir para um arquivo: `mindstone --text soma.ss 1 2 > total.txt`.
- `mindstone build --text soma.ss` gera um programa assim.

## Ler o que se digita

`sys.ReadLine("Nome? ")` mostra a pergunta, espera a pessoa digitar e devolve a linha
como texto. A pergunta é opcional.

```stonescript trecho
// adivinhe.ss
var segredo = rng % 100 + 1
var palpite
for i = 1 .. 7
  palpite = int.Parse(sys.ReadLine("De 1 a 100: "))
  ?palpite = segredo
    >Acertou!
    break
  ?palpite < segredo
    >É maior
  :
    >É menor
```

- Quando a entrada acaba, devolve `null`. É o que acontece no fim de um arquivo, em
  `mindstone --text contar.ss < nomes.txt`, ou com Ctrl+D no terminal.
- Só funciona com `--text`. Num jogo, devolve `null` sem esperar: use um
  [campo de texto](interface.md).

## Ler e gravar

| Função | Faz |
|---|---|
| `file.Read(caminho)` | devolve o texto do arquivo, ou `null` se ele não existe; até 16 MB |
| `file.Write(caminho, texto)` | grava, no lugar do que havia |
| `file.Append(caminho, texto)` | acrescenta no fim |
| `file.Exists(caminho)` | diz se o arquivo existe |
| `file.Size(caminho)` | o tamanho em bytes |
| `file.Modified(caminho)` | quando mudou, como `"2027-01-31 08:05:00"` |
| `file.List()`, `file.List(pasta)` | os nomes, em ordem; os de pastas terminam com `/` |
| `file.IsFolder(caminho)` | diz se é uma pasta |
| `file.MakeFolder(caminho)` | cria a pasta |
| `file.Copy(de, para)` | copia um arquivo ou uma pasta inteira |
| `file.Move(de, para)` | move ou renomeia |
| `file.Delete(caminho)` | apaga um arquivo ou uma pasta vazia |
| `file.Delete(pasta, true)` | apaga a pasta com tudo o que há nela |
| `file.Export(caminho)` | deixa a pessoa escolher onde salvar uma cópia; `false` se não há como |

- `Write`, `Append`, `Copy` e `Move` criam as pastas que faltam.
- `Copy` e `Move` nunca substituem: se o destino já existe, devolvem `false`.
  `Delete` também devolve se deu certo.
- Não conseguir gravar com `Write`, `Append` ou `MakeFolder` é erro de execução.
- `file.Export` abre a janela de salvar no computador, a tela de arquivos no
  Android e um download no navegador. Em programas de texto, devolve `false`.

`file.Write` grava a cada frame se ficar solto no script de um jogo. Ponha-o
dentro de uma condição.

## A pasta do programa

Os caminhos usam `/` e são sempre relativos a uma pasta. O script não sai dela:
`..`, caminhos absolutos e atalhos para fora são erro.

- **Sem opção**, é uma pasta só do programa, guardada com os
  [dados dele](dados.md#onde-fica). Funciona em todos os sistemas, e num jogo
  também.
- **Com `--files PASTA`**, é a pasta que você escolher. É assim que um script
  mexe nos seus arquivos: `--files .` é a pasta atual.

Cuidado: com `--files`, o script pode mudar e apagar tudo o que há nessa pasta.
Só use com um script em que você confia.

`Read`, `Exists`, `Size`, `Copy` e `Export` também acham os arquivos que
[vêm com o programa](arquivos.md#ler-arquivos-de-texto) e os que
[`http.Download`](rede.md) baixou. Esses nunca mudam: gravar com o mesmo nome cria
uma cópia na pasta do programa, e ela passa a valer.

## Um exemplo

Troca uma palavra por outra em todos os `.txt` de uma pasta, e guarda o original:

```stonescript trecho
// trocar.ss
var novo
for nome : file.List()
  ?nome = ".txt"
    novo = string.Join(sys.args[1], string.Split(file.Read(nome), sys.args[0]))
    ?file.Copy(nome, "antes/" + nome)
      file.Write(nome, novo)
      >@nome@ pronto
```

```sh
mindstone --text --files ~/notas trocar.ss gato cachorro
```

## No celular

O terminal do [app Android](ide-android.md#terminal-e-console) aceita as mesmas
opções: `mindstone run --text --files . soma.ss 20 22`. O que você digitar enquanto o
programa roda vai para `sys.ReadLine`. Sem `--text`, o script abre
como jogo e também recebe os argumentos. Caracteres como `*` não viram listas de
arquivos ali.
