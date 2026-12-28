# JSON

JSON is a text format for lists and objects. Use it to save the state of a game,
read levels written in files and talk to other programs.

```stonescript rodar 40x5
var text = ascii
{"name": "Ana", "items": ["key", "map"]}
asciiend
var player = json.Parse(text)
>`1,1,@player.name@ has @player.items.Count()@ items
>`1,2,The first is: @player.items[0]@
```

| Function | Does |
|---|---|
| `json.Parse(text)` | reads the text and returns the value |
| `json.Text(value)` | writes the value as text, on one line |
| `json.Object()` | creates an empty object |

A JSON list becomes a list, and a JSON object becomes an object:

| Use | Does |
|---|---|
| `o.name` | reads; if it does not exist, the script stops with an error |
| `o.name = value` | creates or replaces |
| `o.Get(name)`, `o.Get(name, default)` | reads; if it does not exist, returns `null` or the default |
| `o.Set(name, value)` | creates or replaces, with any name |
| `o.Has(name)` | tells whether it exists |
| `o.Keys()` | lists the names, in order |

Upper and lower case matter in the names.

## Saving lists and objects

`storage` keeps only simple values. With JSON, a list or an object fits in a
text:

```stonescript rodar 40x4
var map = json.Parse(storage.Get("map", "[]"))
?loc.begin
  map.Add(time)
  storage.Set("map", json.Text(map))
>`1,1,Saved items: @map.Count()@
```

## Building an object

```stonescript rodar 40x4
var record = json.Object()
record.name = "Ana"
record.points = 120
>`1,1,@json.Text(record)@
```

## Rules

- A text that is not JSON stops the script, and the error shows the line and the
  column.
- An integer too big for StoneScript becomes a decimal number.
- Lists and objects go up to 64 levels, one inside another.
- `json.Text` writes numbers, texts, booleans, `null`, lists, JSON objects and
  [Lua](lua.md) tables. An empty Lua table comes out as `[]`.

In Lua, use `stone.json`. A name that is not in the object gives `nil`.
