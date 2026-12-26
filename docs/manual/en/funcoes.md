# Functions

<!-- arte: funcoes 7 -->

```stonescript rodar 40x4
func Double(n)
  return n * 2

>`1,1,Twice 21 is @Double(21)@
```

- `func` goes at the outer level of the file, never inside another function or a
  `?`.
- It can be called before the line where it appears.
- `return` gives back a value. Without it, the function gives back `null`.
- A missing argument is `null`. One too many is an error.
- Functions can call themselves, up to 215 levels.

## The function's variables

A `var` inside the function starts over at **each call**, unlike the `var` of
the file:

```stonescript rodar 40x4
var total = 0

func Add(last)
  var sum = 0
  for i = 1..last
    sum = sum + i
  total = sum

Add(10)
>`1,1,1 + 2 + ... + 10 = @total@
```

The function reads and changes the file's variables (`total`). If a parameter
has the same name, use `this.total` for the file's one.

## Functions as values

The name without parentheses is the function itself. You can store it, pass it
on and call it later:

```stonescript rodar 40x4
func Loud(s)
  return string.ToUpper(s)
func Apply(f, value)
  return f(value)

>`1,1,@Apply(Loud, "stone")@
```

This is how [components](interface.md) tell the script something:
`button.SetPressed(OnClick)`.

## Lists and objects

Numbers and texts are copied when passed to a function. Lists and objects are
not: if the function changes the list, the caller sees the change.
