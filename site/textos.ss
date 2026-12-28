// Os textos do site em cada idioma, na ordem de IDIOMAS. O manual em si fica
// em docs/manual (português) e nas pastas en, es e ru dela.
var IDIOMAS = [["pt", "Português"], ["en", "English"], ["es", "Español"], ["ru", "Русский"]]
var idioma = 0

var TEXTOS = [
^["inicio", "Início", "Home", "Inicio", "Главная"],
^["menu", "Menu", "Menu", "Menú", "Меню"],
^["buscar", "Buscar", "Search", "Buscar", "Поиск"],
^["animacoes", "Animações", "Animations", "Animaciones", "Анимация"],
^["tamanho", "Tamanho", "Size", "Tamaño", "Размер"],
^["titulo", "manual e jogos em ASCII", "manual and ASCII games", "manual y juegos en ASCII", "руководство и ASCII-игры"],
^["secao_sumiu", "Essa seção não existe mais nesta página.", "This page no longer has that section.", "Esa sección ya no existe en esta página.", "Этого раздела на странице больше нет."],
^["abra", "Abra no navegador: ", "Open in the browser: ", "Abre en el navegador: ", "Откройте в браузере: "],
^["copiado", "Copiado.", "Copied.", "Copiado.", "Скопировано."],
^["copiar_so_web", "Copiar só funciona no navegador.", "Copying only works in the browser.", "Copiar solo funciona en el navegador.", "Копирование работает только в браузере."],
^["animacoes_sim", "Animações ligadas.", "Animations on.", "Animaciones activadas.", "Анимация включена."],
^["animacoes_nao", "Animações desligadas.", "Animations off.", "Animaciones desactivadas.", "Анимация выключена."],
^["estreito", "Este jogo precisa de {0} colunas: abra numa tela maior, ou diminua as letras no topo.", "This game needs {0} columns: use a wider screen, or make the letters smaller at the top.", "Este juego necesita {0} columnas: usa una pantalla más ancha o reduce las letras arriba.", "Этой игре нужно {0} столбцов: откройте её на широком экране или уменьшите буквы вверху."],
^["clique_para_jogar", "Clique para jogar; Esc pausa", "Click to play; Esc pauses", "Haz clic para jugar; Esc pausa", "Щёлкните, чтобы играть; Esc — пауза"],
^["reiniciar", "Reiniciar", "Restart", "Reiniciar", "Заново"],
^["copiar", "Copiar", "Copy", "Copiar", "Копировать"],
^["lema", "Jogos em ASCII, com uma linguagem pequena, em qualquer tela.", "ASCII games, in a small language, on any screen.", "Juegos en ASCII, con un lenguaje pequeño, en cualquier pantalla.", "ASCII-игры на маленьком языке для любого экрана."],
^["apresentacao", "O {0} é um interpretador livre de StoneScript, a linguagem do Stone Story RPG. Ele roda no terminal, numa janela, no Android e no navegador. Este site é um programa em StoneScript: menu, busca, texto e desenhos.", "{0} is a free interpreter for StoneScript, the language of Stone Story RPG. It runs in the terminal, in a window, on Android and in the browser. This site is a StoneScript program: menu, search, text and drawings.", "{0} es un intérprete libre de StoneScript, el lenguaje de Stone Story RPG. Funciona en la terminal, en una ventana, en Android y en el navegador. Este sitio es un programa en StoneScript: menú, búsqueda, texto y dibujos.", "{0} — свободный интерпретатор StoneScript, языка игры Stone Story RPG. Он работает в терминале, в окне, на Android и в браузере. Этот сайт — программа на StoneScript: меню, поиск, текст и рисунки."],
^["baixar", "Baixar", "Download", "Descargar", "Скачать"],
^["primeiro_jogo", "Primeiro jogo", "First game", "Primer juego", "Первая игра"],
^["jogar", "Jogar", "Play", "Jugar", "Играть"],
^["sem_pagina", "Página não encontrada", "Page not found", "Página no encontrada", "Страница не найдена"],
^["sem_pagina_2", "O endereço pode ter mudado. Use o menu ou a busca.", "The address may have changed. Use the menu or the search.", "La dirección puede haber cambiado. Usa el menú o la búsqueda.", "Возможно, адрес изменился. Воспользуйтесь меню или поиском."],
^["no_github", "Ler ou corrigir esta página no GitHub", "Read or fix this page on GitHub", "Leer o corregir esta página en GitHub", "Читать или исправить эту страницу на GitHub"],
^["dica_busca", "O que você procura?", "What are you looking for?", "¿Qué buscas?", "Что вы ищете?"],
^["esc_fecha", "Esc fecha", "Esc closes", "Esc cierra", "Esc — закрыть"],
^["nada", "Nada encontrado. Tente outra palavra.", "Nothing found. Try another word.", "Sin resultados. Prueba otra palabra.", "Ничего не найдено. Попробуйте другое слово."],
^["resultados", "Resultados: ", "Results: ", "Resultados: ", "Найдено: "],
^["teclas_busca", " · ↑↓ escolhe · Enter abre · Esc fecha", " · ↑↓ choose · Enter opens · Esc closes", " · ↑↓ elige · Enter abre · Esc cierra", " · ↑↓ выбор · Enter — открыть · Esc — закрыть"]
^]

// Os títulos dos avisos, para o pacote markdown.
var AVISOS = [["DICA", "ATENÇÃO", "IMPORTANTE", "NOTA"], ["TIP", "WARNING", "IMPORTANT", "NOTE"], ["CONSEJO", "ATENCIÓN", "IMPORTANTE", "NOTA"], ["СОВЕТ", "ВНИМАНИЕ", "ВАЖНО", "ПРИМЕЧАНИЕ"]]

// O que está escrito dentro das animações e dos jogos das páginas: o trecho do
// código em português e o que entra no lugar dele.
var TRECHOS = [
^["[linhas, lexer, parser, ~executa~, tela]", "[lines, lexer, parser, ~run~, screen]", "[líneas, lexer, parser, ~ejecuta~, pantalla]", "[~строки~, lexer, parser, ~запуск~, ~экран~]"],
^["commits: ", "commits: ", "commits: ", "коммиты: "],
^["#ffd75f,recorde", "#ffd75f,best", "#ffd75f,récord", "#ffd75f,рекорд"],
^["#c8c8d0,jogo", "#c8c8d0,game", "#c8c8d0,juego", "#c8c8d0,игра"],
^["#a8e08a,jogo", "#a8e08a,game", "#a8e08a,juego", "#a8e08a,игра"],
^["um site", "a site", "un sitio", " сайт"],
^["(jogo fechado)", "(game closed)", "(juego cerrado)", "(игра закрыта)"],
^["  vida?  ", "  life?  ", "  vida?  ", " жизнь?  "],
^["?  joga", "?  plays", "?  juega", "?  играет"],
^[":  fim de jogo", ":  game over", ":  fin del juego", ":  конец игры"],
^["[~jogo.exe~, ~Jogo.app~, ~jogo.apk~, ~jogo.html~, ~jogo (Linux)~]", "[~game.exe~, ~Game.app~, ~game.apk~, ~game.html~, ~game (Linux)~]", "[~juego.exe~, ~Juego.app~, ~juego.apk~, ~juego.html~, ~juego (Linux)~]", "[~game.exe~, ~Game.app~, ~game.apk~, ~game.html~, ~game (Linux)~]"],
^["jogo.ss", "game.ss", "juego.ss", "game.ss"],
^["var media = soma / total", "var mean = sum / total", "var media = suma / total", "var mean = sum / total"],
^["Dobro( n )", "Double( n )", "Doble( n )", "Double( n )"],
^["[~escrever~, ~guardar~, ~gerar~]", "[~write~, ~save~, ~build~]", "[~escribir~, ~guardar~, ~generar~]", "[~писать~, ~хранить~, ~собрать~]"],
^["Olá! Eu sou um [color=#ffd75f]painel[/color].", "Hello! I am a [color=#ffd75f]panel[/color].", "¡Hola! Soy un [color=#ffd75f]panel[/color].", "Привет! Я [color=#ffd75f]панель[/color]."],
^["~Botão~", "~Button~", "~Botón~", "~Кнопка~"],
^["[vida, nome, vivo, itens]", "[~life~, ~name~, ~alive~, ~items~]", "[~vida~, ~nombre~, ~vivo~, ~items~]", "[~life~, ~name~, ~alive~, ~items~]"],
^["um arquivo .html", "one .html file", "un archivo .html", "один файл .html"],
^["c8c8d0,pontos", "c8c8d0,dots", "c8c8d0,puntos", "c8c8d0,точки"],
^["c8c8d0,fundo", "c8c8d0,background", "c8c8d0,fondo", "c8c8d0,фон"],
^["sem servidor", "no server", "sin servidor", "без сервера"],
^["Pontos: ", "Score: ", "Puntos: ", "Счёт: "],
^["Recorde: ", "Best: ", "Récord: ", "Рекорд: "],
^["Olá! Este é um script StoneScript no terminal.", "Hello! This is a StoneScript script.", "¡Hola! Esto es un script de StoneScript.", "Привет! Это скрипт на StoneScript."],
^["tecla: ", "key: ", "tecla: ", "клавиша: "],
^["Use as setas para mover o asterisco.", "Use the arrows to move the asterisk.", "Usa las flechas para mover el asterisco.", "Двигайте звёздочку стрелками."],
^["Esc para sair", "Esc to leave", "Esc para salir", "Esc — выход"],
^["[ ILHA  ", "[ ISLE  ", "[ ISLA  ", "[ ОСТРОВ "]
^]

func T(chave)
  for t : TEXTOS
    ?string.Equals(t[0], chave)
      return t[idioma + 1]
  return chave

// O código de uma animação ou de um jogo no idioma da página. Nas tabelas, ~
// vale por aspas, que não cabem num texto.
func Codigo(codigo, aspas)
  ?idioma = 0
    return codigo
  for t : TRECHOS
    var de = string.Join(aspas, string.Split(t[0], "~"))
    ?string.IndexOf(codigo, de) >= 0
      codigo = string.Join(string.Join(aspas, string.Split(t[idioma], "~")), string.Split(codigo, de))
  return codigo

// "ru-RU" -> 3; -1 se não há tradução.
func DoCodigo(codigo)
  codigo = string.ToLower(codigo)
  ?string.Size(codigo) > 2
    ?!string.Equals(string.Sub(codigo, 2, 1), "-")
      return -1
    codigo = string.Sub(codigo, 0, 2)
  for i = 0 .. IDIOMAS.Count() - 1
    ?string.Equals(IDIOMAS[i][0], codigo)
      return i
  return -1
