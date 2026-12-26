# Fechamento das etapas 1 a 3 do IDE

Projetos e arquivos (1), build no celular (2) e versões com git (3). Aqui
ficam as decisões tomadas durante o trabalho, com o que cada uma custa, e os
problemas menores conhecidos que ficaram para depois.

## Etapa 1: projetos e arquivos

### Decisões

- `ToolsActivity.open` ficou um tempo com a forma antiga, entre duas tarefas. Custo: nenhum.
- Os testes sem emulador rodam também na CI do app. Custo: cerca de 1 minuto.
- Atalhos feitos com `ln -s` ficam escondidos, não são exportados e nunca são seguidos ao apagar. Custo: não aparecem na árvore.
- A tela do projeto trata a rotação sozinha, para manter o desfazer. Custo: nenhum.
- Os testes de aparência usam o modo noturno do AppCompat. Custo: nenhum.
- O que o revisor deixou sem julgar fica como está. Custo: renomear um projeto com `mv` no terminal deixa os saves para trás.

### Problemas menores

- Trocar entre claro e escuro perde o desfazer, o cursor e a rolagem.
- A aba aberta de `project.cfg` fica desatualizada depois de trocar o script principal.
- Uma tela de ferramentas antiga pode travar quando uma segunda foi aberta.
- Apagar `sons/a.ss` também apaga o save de `sons_a.ss`.
- Os saves de pacotes instalados para todos os projetos não acompanham a atualização.
- Um zip exportado pode não ser aceito de volta: nomes com `:` ou `\`, mais de 5.000 arquivos ou mais de 200 MB.
- Uma tarefa em segundo plano perde o resultado se a tela for recriada.
- Uma falha ao apagar um projeto não é avisada.
- A árvore de arquivos é lida na thread da tela.
- `storage_key` resolve dois caminhos a cada chamada.
- Os jogos gerados podem piscar em branco ao abrir no modo claro.

## Etapa 2: build no celular

### Decisões

- Erro de sintaxe em Lua também impede o build, no PC também. Custo: um arquivo Lua quebrado que o jogo nunca usa precisa ser consertado.
- Um jogo novo recebe um nome de pacote livre, pulando também os já usados e os instalados. Custo: nenhum.
- O nome do jogo só é gravado quando difere do nome do projeto. Custo: nenhum para jogos com nome.
- Jogos gerados e a chave ficam fora do backup do Google. Custo: sem a cópia da chave, desinstalar o app perde a chave.
- O motor cria a chave; o app só copia e restaura. Custo: nenhum.
- Um `icone.png` que já existia não é sobrescrito. Custo: nenhum.
- O IDE declara `<queries>` para ver um jogo em conflito; os jogos não. Custo: nenhum para os jogos.
- Os avisos têm os botões "Separar" e "Gerar de novo". Custo: "Separar" cria um app novo para o Android e apaga o APK antigo do projeto.
- Assinatura diferente abre a página do app no Android, em vez de desinstalar direto. Custo: um toque a mais.
- Os passos dos emuladores ficam em `android/tools/ci-emulator.sh`. Custo: nenhum.
- Scripts renomeados guardam o nome do save em `project.cfg` (`save.NOVO = ANTIGO`). Custo: uma linha a mais; `mv` no terminal não é seguido.
- Não verificado: imagens HEIC, celulares de verdade, TalkBack e letras grandes, `.p12` do OpenSSL 3 no Android 7. Custo: pode precisar de conserto.

### Problemas menores

- Se o projeto e um pacote global têm um arquivo no mesmo caminho, o jogo recebe o do projeto.
- O ícone pode ser trocado durante um build.
- Remover e escolher o ícone de novo cria `icone2.png`, `icone3.png`…
- Um ícone enorme escrito à mão em `project.cfg` é aberto inteiro.
- Uma chave ilegível esconde os resultados na tela.
- Em aparelhos sem instalador ou sem a tela de ajustes, tocar em Instalar fecha o app.
- Nomes de jogo muito longos perdem a versão no nome do arquivo.
- O commit `e5dbcf6` ficou sem título.

## Etapa 3: versões com git

### Decisões

- A conferência contra o git de verdade é um segundo modo de `test_git`. Custo: nenhum.
- Os arquivos temporários do app são ignorados por uma regra em memória. Custo: o git do PC mostraria uma sobra dessas.
- Uma pasta com repositório próprio só impede salvar se estiver marcada, e não impede voltar. Custo: o conteúdo dela não entra em nenhuma versão.
- "Voltar" é uma operação própria: confere tudo, prepara os arquivos à parte e só então troca. Custo: é código nosso, não o checkout da libgit2.
- Se um arquivo que não está em nenhuma versão estiver no caminho, voltar é recusado antes de mudar qualquer coisa. Custo: é preciso mover esse arquivo.
- Arquivos ignorados e fora das versões não são tocados ao voltar. Custo: eles continuam na pasta.
- Ao voltar por cima de uma mudança no `.gitignore`, o que estava ignorado é anotado em `.git/info/exclude`. Custo: continua ignorado neste projeto mesmo que o `.gitignore` mude.
- Um atalho no lugar de um arquivo de uma versão é removido ao voltar ou desfazer. Custo: precisa ser refeito.
- Finais de linha do Windows não contam como mudança (`autocrlf=input`, só em memória). Custo: arquivos novos são gravados no histórico com final de linha do Unix.
- No Android, a libgit2 usa o `regcomp` do sistema e `-Oz`, para caber no limite de 4 MB. Custo: nenhum conhecido.
- Compilar o app exige `tar`. Custo: já existe no Linux, no macOS e no Windows 10 ou mais novo.
- A lista mostra 20 arquivos mudados e um botão para o resto. Custo: um toque a mais.
- As abas abertas são comparadas pelo texto, porque o Android 7 marca a hora só em segundos. Custo: os arquivos abertos são relidos ao voltar para a tela.
- `git restore` não pergunta, como no git, mas recusa arquivos novos. Custo: mudanças num arquivo já versionado se perdem, como digitado.
- O que o revisor deixou sem julgar fica como está: arquivos do Git LFS aparecem mudados, repositórios SHA-256 são recusados, o histórico não é compactado, e `mindstone pkg` não espera uma volta terminar. Custo: projetos raros vindos do PC; um histórico muito longo ocupa mais.

### Problemas menores

- Uma linha muito longa (900 KB) vai inteira para a tela e pode travá-la.
- "Tudo fica no celular" não é exato: o backup do Android inclui o histórico, o nome e o e-mail. Um histórico longo também conta para o limite de 25 MB do backup.
- Mudanças dentro de um submódulo não aparecem na lista. Elas também nunca são tocadas.
- Se a bateria acabar no mesmo segundo em que uma versão é salva, ela pode se perder.
- Desfazer mudanças enquanto outra aba é digitada pode perder o que foi digitado.
