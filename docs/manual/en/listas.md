# Lists

A list (array) holds several values in order. The first position is 0:

```stonescript rodar 40x5
var items = [sword, shield]
?loc.begin
  items.Add("potion")
>`1,1,First: @items[0]@
>`1,2,There are @items.Count()@: @items@
```

A list can mix types and hold other lists: `[[1, 2], [3, 4]]`. The declaration
can take several lines inside the brackets.

## Functions

| Use | Does |
|---|---|
| `a[i]` | reads position `i`; outside the list it is an error |
| `a[i] = v` or `a.Emplace(i, v)` | changes the value |
| `a.Add(v)` | adds at the end |
| `a.Insert(i, v)` | inserts at position `i` |
| `a.RemoveAt(i)` | takes the value out and gives it back |
| `a.Clear()` | empties it |
| `a.Count()` | how many items there are |
| `a.Contains(v)` | `true` if `v` is in the list |
| `a.IndexOf(v)` | the position of `v`, or `-1` |
| `a.Sort()` | sorts from smallest to largest |

`Contains` and `IndexOf` compare exactly, unlike `=` between texts.

## A swarm of things

The most common use in games is a list of simple objects, each one a list
`[x, y, speed]`:

```stonescript rodar 40x8
var drops = []
?loc.begin
  for i = 1..20
    drops.Add([rng % 40, rng % 8, 1 + rng % 3])
for d : drops
  ?time % (5 - d[2]) = 0
    d[1] = (d[1] + 1) % 8
  >`@d[0]@,@d[1]@,#7fd7ff,|
```

## Removing while going through

Go from the end to the start, so the positions still to come do not change:

```stonescript
var shots = [3, 50, 12]
?shots.Count() > 0
  for i = shots.Count() - 1 .. 0
    ?shots[i] > 40
      shots.RemoveAt(i)
```

## References

`b = a` does not copy the list: both are the same one. To copy it, create
another and add the items one by one.
