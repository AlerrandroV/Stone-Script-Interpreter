# Operators

## Arithmetic

| Operator | Does | Example |
|---|---|---|
| `+` | adds, or joins texts | `2 + 3` is `5`; `"a" + 1` is `"a1"` |
| `-` | subtracts | `2 - 3` is `-1` |
| `*` | multiplies | `2 * 3` is `6` |
| `/` | divides | `7 / 2` is `3`; `7 / 2.0` is `3.5` |
| `%` | remainder | `7 % 3` is `1` |

Between two integers, division **rounds down**: `-5 / 2` is `-3`. If one side has
decimals, so does the result. Dividing by zero is an error.

`+` joins from left to right: `1 + 2 + " x"` is `"3 x"`, and `"x " + 1 + 2` is
`"x 12"`.

## Comparisons

| Operator | Between numbers | Between texts |
|---|---|---|
| `=` | equal | the left one **contains** the right one |
| `!` | different | does not contain |
| `<` `>` `<=` `>=` | order | alphabetical order |

Between texts, `=` ignores upper and lower case and looks for one inside the
other:

```stonescript rodar 40x5
var place = "Ice Cave"
?place = ice
  >`1,1,#a8e08a,"ice" is in the name
?!string.Equals(place, ice)
  >`1,2,#d7afff,but it does not equal "ice"
```

For exact equality, use `string.Equals(a, b)`.

> [!WARNING]
> Every text contains the empty text: `?name = ""` is always true. To know
> whether a text is empty, use `?string.Size(name) = 0`.

`=` at the start of a line is an assignment; anywhere else it is a comparison.
So `var full = life = 100` stores `true` or `false`.

## Logic

| Operator | Means |
|---|---|
| `&` | and |
| `\|` | or |
| `!` before the value | not |

The right side is only worked out if it is needed.

## Order

From the first to be worked out to the last:

1. `.` `[]` `()`
2. `!` and `-` before the value
3. `*` `/` `%`
4. `+` `-`
5. `=` `!` `<` `>` `<=` `>=`
6. `&`
7. `|`

Parentheses change the order. `a < b < c` is an error: write `a < b & b < c`.
