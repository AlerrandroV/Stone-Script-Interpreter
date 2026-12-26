# Справочник по ui

Для начала прочитайте [Компоненты интерфейса](interface.md). Отмеченное ◆ есть
только в `mindstone`, а в `ui` из Stone Story его нет.

## ui

| Запись | Что делает |
|---|---|
| `ui.root` | панель, в которой лежит всё |
| `ui.AddPanel()` | создаёт [панель](#panel) |
| `ui.AddText([text])` | создаёт [текст](#text) |
| `ui.AddButton()` | создаёт [кнопку](#button) |
| `ui.AddAnim(pictures)` | создаёт [анимацию](#anim) |
| `ui.AddCanvas()` | создаёт [холст](#canvas) |
| `ui.AddScroll()` ◆ | создаёт панель с [прокруткой](#scroll) |
| `ui.AddTable()` ◆ | создаёт [таблицу](#table) |
| `ui.AddList()` ◆ | создаёт [список](#list) |
| `ui.AddTabs()` ◆ | создаёт [вкладки](#tabs) |
| `ui.AddInput()` ◆ | создаёт [текстовое поле](#input) |
| `ui.AddStage([code])` ◆ | создаёт [сцену](#stage) |
| `ui.AddStyle(text)` | создаёт стиль рамки и возвращает его номер |
| `ui.Clear()` | убирает всё с экрана |
| `ui.typing` ◆ | `true`, если клавиатура у поля или сцены |

Каждый компонент появляется внутри `ui.root`. `panel.Add(c)` переносит его в другое
место.

`ui.AddStyle` принимает 9 символов: верхнюю строку, среднюю и нижнюю.

```stonescript rodar 40x7
var style = ui.AddStyle("*=*! !*=*")
?loc.begin
  var p = ui.AddPanel()
  p.style = style
  p.color = #ffd75f
```

## component

У каждого компонента есть:

| Свойство | По умолчанию | Значение |
|---|---|---|
| `component.x`, `component.y` | 0 | сдвиг от места крепления |
| `component.w`, `component.h` | 20 × 5 | размер; зависит от вида |
| `component.dock` | `center_center` | точка родителя, где он закреплён |
| `component.anchor` | `center_center` | точка компонента, которая там закреплена |
| `component.dx`, `component.dy` | `center` | две части `dock` |
| `component.ax`, `component.ay` | `center` | две части `anchor` |
| `component.absoluteX`, `component.absoluteY` | | положение на экране (только чтение) |
| `component.parent` | | панель, в которой он лежит (только чтение) |
| `component.visible` | `inherit` | `true`, `false` или `inherit` (как у родителя) |
| `component.bg` ◆ | `""` | цвет фона |

`component.Recycle()` убирает компонент с экрана.

## panel

| Запись | Значение |
|---|---|
| `panel.color` | цвет рамки |
| `panel.style` | от 1 до 8, [стили draw.Box](desenho.md#стили-рамок); у отрицательного прозрачная середина; 0 ◆ — без рамки |
| `panel.clip` | `true` обрезает то, что выходит за панель |
| `panel.children` | список компонентов внутри |
| `panel.Add(c, [position])` | кладёт `c` в панель; позиция задаёт порядок рисования |
| `panel.Remove(c)` | убирает компонент или тот, что под этим номером |
| `panel.Clear()` | убирает все |

## scroll

Панель ◆ со всем, что есть у [panel](#panel), с уже включённым `clip` и без рамки.
Прокручивается колесом, пальцем или полосой.

| Свойство | Значение |
|---|---|
| `scroll.scrollY` | первая видимая строка |
| `scroll.maxScroll` | наибольшее значение `scrollY` (только чтение) |
| `scroll.contentH` | высота содержимого (только чтение) |
| `scroll.bar` | показывает полосу |

## text

| Запись | Значение |
|---|---|
| `text.text` | текст вместе с [метками](interface.md#текст-с-цветами-и-ссылками) |
| `text.color` | цвет |
| `text.align` | `left`, `center` или `right` |
| `text.lines` | строки после переноса, без меток (только чтение) |
| `text.wrap` ◆ | `true` переносит по ширине |
| `text.Fit()` ◆ | подгоняет `h` под текст и возвращает высоту |
| `text.SetLinked(f)` ◆ | вызывает `f(text, target)` при щелчке по ссылке |

Если `w` не задано, ширина равна самой длинной строке.

## button

| Запись | Значение |
|---|---|
| `button.text` | что на ней написано |
| `button.tcolor` | цвет текста |
| `button.bcolor` | цвет рамки |
| `button.hcolor` | цвет выделения |
| `button.style` | как в `panel.style`; если `h` меньше 3, рамки нет |
| `button.align` ◆ | `left`, `center` или `right` |
| `button.hover` ◆ | `true`, когда на ней указатель |
| `button.sound` | сохраняется, но звука нет |
| `button.SetPressed(f)` | вызывает `f(button)` при щелчке |
| `button.SetDown(f)` | когда кнопку нажали |
| `button.SetUp(f)` | когда её отпустили на ней же |

У ваших функций может быть меньше параметров или не быть совсем.

## anim

Рисунки лежат в одной строке и разделены строкой `%%`. `#` прозрачен.

| Запись | Значение |
|---|---|
| `anim.color` | цвет |
| `anim.duration` | длительность круга в кадрах |
| `anim.loop` | начинается снова после конца |
| `anim.playOnStart` | начинается сама |
| `anim.frame` | текущий рисунок |
| `anim.playing`, `anim.paused` | состояние (только чтение) |
| `anim.flipX`, `anim.flipY` | отражение |
| `anim.pivotX`, `anim.pivotY` | точная подстройка положения |
| `anim.gamePause` | принимается, но ни на что не влияет |
| `anim.Play()`, `anim.Pause()`, `anim.Stop()` | играть, пауза, вернуться к началу |
| `anim.Load(pictures)` | меняет рисунки |
| `anim.AddLayer(pictures)` | кладёт сверху ещё один слой, в такт, и возвращает его |

## canvas

| Запись | Значение |
|---|---|
| `canvas.Set(letter)` | заполняет всё |
| `canvas.Set(x, y, letter)` | рисует клетку |
| `canvas.Set(x, y, color, letter)` | с цветом буквы |
| `canvas.Set(x, y, color, background, letter)` | с обоими цветами |
| `canvas.SetFG(color)`, `canvas.SetFG(x, y, color)` | только цвет буквы |
| `canvas.SetBG(color)`, `canvas.SetBG(x, y, color)` | только фон |
| `canvas.Get(x, y)` | буква, которая там стоит |
| `canvas.Print(x, y, color, text)` ◆ | пишет текст |
| `canvas.Clear()` ◆ | стирает всё |
| `canvas.blend` | как смешивается с тем, что сзади: `opaque`, `multiply`, `divide`, `add`, `subtract` |

Рисование за пределами холста ничего не делает.

## table

| Запись | Значение |
|---|---|
| `table.rows` | список строк, каждая — список ячеек |
| `table.header` | `true` выделяет первую строку |
| `table.color`, `table.hcolor`, `table.bcolor` | цвета текста, заголовка и линий |
| `table.lines` | нарисованные строки (только чтение) |
| `table.Fit()` | подгоняет `h` и возвращает высоту |
| `table.SetLinked(f)` | как в `text.SetLinked` |

Если `w` меньше содержимого, ячейки переносятся на несколько строк. Изменив данные,
присвойте `rows` ещё раз.

## list

| Запись | Значение |
|---|---|
| `list.items` | список строк |
| `list.selected` | номер выбранного элемента |
| `list.color`, `list.scolor`, `list.sbg` | цвета элемента, выбранного и его фона |
| `list.SetChanged(f)` | вызывает `f(list, number)` при выборе |
| `list.scrollY`, `list.maxScroll` | как в `scroll` |

## tabs

Как список, но в одну строку: `tabs.items`, `tabs.selected`, `tabs.color`,
`tabs.scolor`, `tabs.sbg` и `tabs.SetChanged(f)`.

```stonescript rodar 40x5
var tabs
?loc.begin
  tabs = ui.AddTabs()
  tabs.items = ["Карта", "Вещи", "Помощь"]
  tabs.w = 30
  tabs.y = -1
>`6,3,Вкладка @tabs.selected@: @tabs.items[tabs.selected]@
```

## input

| Запись | Значение |
|---|---|
| `input.text` | что написано |
| `input.placeholder` | подсказка, когда поле пустое |
| `input.limit` | наибольшее число букв |
| `input.focused` | есть ли у него клавиатура; можно присвоить |
| `input.color`, `input.bcolor`, `input.hcolor` | цвета текста, рамки и рамки с фокусом |
| `input.style` | как в `panel.style` |
| `input.SetChanged(f)` | вызывает `f(field, text)` при каждом изменении |
| `input.SetSubmitted(f)` | вызывает `f(field, text)` по Enter |

Esc убирает фокус. На телефоне, в приложении или в браузере, касание поля открывает
клавиатуру.

## stage

Выполняет другой скрипт внутри прямоугольника. Смотрите
[Сцены](animacao.md#сцены-uiaddstage).

| Запись | Значение |
|---|---|
| `stage.code` | скрипт; присваивание начинает заново |
| `stage.paused` | замораживает |
| `stage.running` | работает ли она (только чтение) |
| `stage.error` | последнее сообщение об ошибке или `""` (только чтение) |
| `stage.focused` | есть ли у неё клавиатура; можно присвоить |
| `stage.Restart()` | начинает с нуля |
