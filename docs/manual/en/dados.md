# Saving data

<!-- arte: dados 7 -->

`storage` keeps values between one game and the next:

```stonescript rodar 40x4
var visits = 0
?loc.begin
  visits = storage.Incr("visits")
>`1,1,This example opened @visits@ time(s)
```

(In the examples of this manual, the storage lasts only while the page is open.)

| Function | Does |
|---|---|
| `storage.Set(key, value)` | saves |
| `storage.Get(key)` | reads, or gives back `null` |
| `storage.Get(key, default)` | reads, or gives back the default |
| `storage.Has(key)` | tells whether it exists |
| `storage.Incr(key)` | adds 1 to an integer, saves it and gives it back |
| `storage.Incr(key, n)` | adds `n` |
| `storage.Delete(key)` | deletes |
| `storage.Keys()` | lists the keys |

It keeps only numbers, texts, booleans and `null`. Each script has its own
space: an imported file does not see the keys of the other.

## Keeping lists and objects

Join the items in a text, or use the `json` package:

```sh
mindstone pkg install json
```

```stonescript trecho
var json = lua.Import("json")
storage.Set("map", json.encode([1, 2, 3]))
var map = json.decode(storage.Get("map", "[]"))
```

## Where it is kept

| Where it runs | Folder |
|---|---|
| Linux and macOS | `~/.local/share/mindstone/` |
| Windows | `%LOCALAPPDATA%\mindstone\` |
| Game built with `build` | `games/NAME/` inside the folder above |
| Android | private area of the app, separate for each project |
| Browser | the site's IndexedDB |

`--storage FOLDER` chooses another folder, and `--no-storage` keeps it only in
memory.
