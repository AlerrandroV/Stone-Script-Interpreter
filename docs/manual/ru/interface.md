# Компоненты интерфейса

<!-- arte: interface 7 -->

`ui` собирает экраны из компонентов: панелей, кнопок, списков, текстовых полей. Она
следует `ui` из Stone Story и добавляет то, чего не хватало большим программам,
например прокрутку и таблицы. Работает в терминале, в окне, на Android и в
браузере.

## Первая кнопка

```stonescript rodar 40x8
var clicks = 0
var label

func OnClick(b)
  clicks++
  label.text = "Щелчков: " + clicks

?loc.begin
  label = ui.AddText("Щёлкните по кнопке")
  label.h = 1
  label.y = -2
  var b = ui.AddButton()
  b.text = "Щёлк"
  b.h = 3
  b.y = 1
  b.SetPressed(OnClick)
```

Три отличия от [вывода](desenho.md):

- компоненты создаются **один раз**, в `?loc.begin`, и остаются на экране;
- чтобы что-то изменить, меняйте свойство: `label.text = "…"`;
- о щелчке сообщает [функция](funcoes.md#функции-как-значения).

`ui.Clear()` удаляет всё, а `c.Recycle()` — один компонент.

## Положение

`dock` выбирает точку родителя, `anchor` — точку самого компонента, и они
совмещаются. Почти всегда у них одно и то же значение. `x` и `y` сдвигают компонент
оттуда.

```stonescript rodar 40x9
?loc.begin
  for place : [top_left, top_right, center_center, bottom_left, bottom_right]
    var t = null
    t = ui.AddText(place)
    t.h = 1
    t.anchor = place
    t.dock = place
```

Девять точек: `top_left`, `top_center`, `top_right`, `center_left`,
`center_center` (по умолчанию), `center_right`, `bottom_left`, `bottom_center` и
`bottom_right`.

## Панели

Панель объединяет компоненты. Сдвиньте панель, и всё сдвинется вместе с ней:

```stonescript rodar 40x9
var panel
?loc.begin
  panel = ui.AddPanel()
  panel.w = 24
  panel.h = 6
  panel.style = 3
  panel.color = #7fd7ff
  var t = ui.AddText("Внутри панели")
  t.Fit()
  panel.Add(t)
panel.x = math.RoundToInt(math.Sin(time * 0.05) * 7)
```

Новый текст имеет высоту 5 строк, как в исходной игре. `t.Fit()` подгоняет высоту
под написанное, так его легче поставить по центру.

`clip = true` обрезает то, что выходит за панель, а `bg` закрашивает фон.

## Текст с цветами и ссылками

```stonescript rodar 40x5
var notice = ""
func Open(t, target)
  notice = "щелчок: " + target
?loc.begin
  var t = ui.AddText("Немного [color=#ffd75f]золота[/color] и [link=home][color=#7fd7ff]ссылка[/color][/link]")
  t.SetLinked(Open)
>`0,4,#gray,@notice@
```

| Метка | Действие |
|---|---|
| `[color=#цвет]…[/color]` | цвет букв |
| `[bg=#цвет]…[/bg]` | цвет фона |
| `[link=цель]…[/link]` | по тексту можно щёлкнуть; вызывается функция из `SetLinked` |
| `[raw=N]` | показывает следующие N символов как есть |

## Списки, вкладки и поля

```stonescript rodar 40x11
var list
var names = ["яблоко", "банан", "виноград", "апельсин", "лимон", "манго", "инжир"]

func Filter(field, text)
  var found = []
  for n : names
    ?string.IndexOf(n, text) >= 0
      found.Add(n)
  list.items = found

?loc.begin
  var field = ui.AddInput()
  field.placeholder = "Поиск фруктов"
  field.w = 24
  field.y = -4
  field.SetChanged(Filter)
  list = ui.AddList()
  list.w = 24
  list.h = 5
  list.y = 1
  list.items = names
```

Щёлкните по полю, чтобы печатать. `ui.typing` говорит, есть ли клавиатура у
какого-нибудь поля, чтобы игра не реагировала на набранные буквы. На телефоне
касание поля открывает экранную клавиатуру.

## Таблицы

```stonescript rodar 40x8
?loc.begin
  var t = ui.AddTable()
  t.rows = [["Имя", "Очки"], ["Аня", 120], ["Боря", 95]]
```

Первая строка — заголовок. Чтобы сменить данные, присвойте `rows` ещё раз.

## Прокрутка

`ui.AddScroll()` — это панель, которая прокручивается колесом мыши, пальцем или
полосой. Содержимое может быть выше неё:

```stonescript rodar 40x8
?loc.begin
  var r = ui.AddScroll()
  r.w = 30
  r.h = 7
  var y = 0
  for i = 1..20
    var t = null
    t = ui.AddText("Строка " + i)
    t.anchor = top_left
    t.dock = top_left
    t.y = y
    r.Add(t)
    y++
```

## Все компоненты

Каждое свойство и каждая функция описаны в [справочнике по ui](referencia-ui.md).
Анимация и другие скрипты внутри экрана — на странице
[Анимация и сцены](animacao.md).
