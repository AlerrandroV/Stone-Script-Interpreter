# Instruções para agentes neste repositório

MindStone é um interpretador livre de StoneScript em C++17, com runtime para
terminal, janela, navegador e Android, e uma IDE para Android. Projeto de fã,
sem código nem arte do jogo.

## Onde está cada coisa

| Assunto | Arquivo |
|---|---|
| Produto, público e limites | `PRODUCT.md` |
| Código, pastas e fluxo | `docs/manual/arquitetura.md` |
| Preparar a máquina e contribuir | `docs/manual/contribuir.md`; o app, `android/README.md` |
| Regras da linguagem | `docs/SPEC.md` |
| Visual e acessibilidade | `docs/design.md` |
| Verificações, revisão e segurança | `docs/quality.md` |
| Ferramentas de IA e resultados | `docs/setup.md` |
| Desenhos e planos já aprovados | `docs/superpowers/` |

## Conferir

```sh
tools/check.sh            # tudo: motor, testes, clang-tidy e, com Android SDK, o app
tools/check.sh core       # só o motor: compila e testa
ctest --test-dir build -R docs --output-on-failure   # um teste, pelo nome
```

Um erro corrigido ganha um teste que falhava antes. Não pule testes nem afrouxe
regras para passar. A interface do app só se testa no CI, em emuladores.

## O manual muda junto com o código

As páginas de `docs/manual/*.md` são o manual do projeto e o conteúdo do site.
**Toda modificação no código-fonte que mude o que o usuário vê atualiza o
manual no mesmo commit**: função, opção, comportamento, limite ou mensagem.

- Função ou componente novo: descreva na página do assunto e em
  `funcoes-nativas.md` ou `referencia-ui.md`.
- Opção nova de linha de comando: `linha-de-comando.md`.
- Regra da linguagem: a página dela e `docs/SPEC.md`.
- Página nova: ponha no sumário, `docs/manual/README.md`.
- Mudou a estrutura do código: `arquitetura.md`.

O teste `docs` falha se faltar um nome, se um link quebrar ou se um exemplo der
erro. Ele não percebe um texto desatualizado: releia a página.

O manual existe em quatro idiomas: português em `docs/manual/`, e inglês,
espanhol e russo em `docs/manual/{en,es,ru}/`, com os mesmos nomes de arquivo.
**Mudou uma página, mude as quatro no mesmo commit.** Textos do site e palavras
das animações: `site/textos.ss`.

Os textos são escritos primeiro em português. Ilustre os assuntos novos com uma
animação em `site/arte/` sempre que ajudar. O formato está em
`docs/manual/contribuir.md`.

## Pacotes

Uma versão publicada em `registry/` não muda: crie outra versão e atualize o
SHA-256 em `registry/index.txt`.

## Limites do projeto

- Um jogo Android gerado tem menos de 1.000.000 bytes, ou até 1.200.000 com Lua.
  O CI reprova acima disso. Dependência nova só com aprovação.
- Comentários no código em inglês; documentos, commits e textos do app em
  português.
- Mudar a versão no `CMakeLists.txt` na `main` publica um Release. Só então o CI
  gera os binários dos outros sistemas; para conferi-los antes, rode o workflow `CI`
  à mão.
- A chave de assinatura, senhas e tokens nunca entram no repositório, em logs, em
  mensagens de erro ou na conversa. Testes criam as próprias chaves e tokens falsos.

## Trabalho

- Leia o código antes de mudar, reaproveite o que existe e faça a menor mudança
  que resolve por completo. Diga as suposições que alteram o resultado.
- Pedido autorizado vai até o fim. Um bloqueio para só o que depende dele.
- Publicar, falar com terceiros, gastar ou apagar pede autorização própria.
- Trabalho longo: deixe no plano, em `docs/superpowers/plans/`, o que foi feito e
  o que falta. Ao retomar, confira o git e os testes em vez de confiar no registro.
- Respostas em português claro, com frases completas. Pare e responda quando
  perguntarem o andamento, depois continue.

## Ferramentas, se instaladas

Nenhuma é obrigatória para contribuir.

- Superpowers para desenhar, planejar e executar, na medida do pedido.
- Ponytail e Caveman valem para o tamanho da solução e o excesso de palavras, não
  para requisitos, testes, segurança ou clareza.
- RTK resume a saída dos comandos: use `rtk proxy <comando>` para ver tudo.
- Context7 para a documentação de bibliotecas. Nunca envie código, nomes de
  pessoas ou segredos na consulta.
- Graphify: `graphify extract . --code-only --no-cluster` e `graphify query`.
  Confirme no código o que ele disser.
- Subagentes só para trabalho independente ou revisão, um escritor por arquivo.
  Modelo leve em buscas; o da sessão ou mais capaz em segurança e revisão final.
