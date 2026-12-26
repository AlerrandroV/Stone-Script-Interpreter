# Анимация и сцены

## Анимация вручную

Рисунок меняется вместе с `time`. Это самый простой способ:

```stonescript rodar 40x4
var spin = ["|", "/", "-", "\"]
>`2,1,#ffd75f,@spin[time / 5 % 4]@ загрузка
```

Синус даёт плавное движение:

```stonescript rodar 40x7
for x = 0..39
  var y = 0
  y = 3 + math.RoundToInt(math.Sin(x * 0.3 + time * 0.1) * 2.5)
  >`@x@,@y@,#7fd7ff,~
```

## Лист с рисунками: ui.AddAnim

Для фигур, нарисованных по одному рисунку, разделите рисунки строкой `%%`:

```stonescript rodar 40x7
var sheet = ascii
 o
/|\
/ \
%%
\o/
 |
/ \
%%
\o
 |\
/ \
asciiend
?loc.begin
  var a = ui.AddAnim(sheet)
  a.duration = 45
  a.loop = true
  a.color = #ffd75f
  a.Play()
```

Анимация начинается с `a.Play()` или сама, если `a.playOnStart = true`. `duration` —
длительность всего круга в кадрах. `a.Pause()`, `a.Play()` и `a.Stop()` управляют
ею, а `flipX` отражает. `#` прозрачен.

## Раскраска клеток: ui.AddCanvas

Холст помнит нарисованное, в отличие от экрана, который очищается в каждом кадре:

```stonescript rodar 40x8
var c
?loc.begin
  c = ui.AddCanvas()
  c.w = 40
  c.h = 8
c.Set(rng % 40, rng % 8, color.Random(), "█")
```

## Сцены: ui.AddStage

Сцена выполняет **другой скрипт** внутри прямоугольника, отдельно от остальных: у
него свои переменные, свой экран и storage только в памяти. Анимация и примеры в
этом руководстве — это сцены.

```stonescript rodar 40x9
var code = ascii
draw.Bg(0, 0, #202040, screen.w, screen.h)
>`@time / 3 % screen.w@,2,#ffd75f,●
>`1,0,другой скрипт
asciiend
?loc.begin
  var p = ui.AddStage(code)
  p.w = 24
  p.h = 5
```

- `screen.w` и `screen.h` внутри сцены — это её собственный размер.
- Она работает, только пока видна. `p.paused = true` замораживает её, а
  `p.Restart()` начинает заново.
- После щелчка она получает клавиатуру; Esc возвращает её обратно.
- Ошибка показывается в последней строке сцены и в `p.error` и не останавливает
  внешнюю игру.
- Внутри сцен могут быть другие сцены, до 3 уровней.

Чтобы загрузить файл, используйте `ui.AddStage(file.Read("scene.ss"))`.
