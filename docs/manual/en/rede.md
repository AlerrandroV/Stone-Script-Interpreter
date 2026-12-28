# Network

<!-- arte: rede 7 -->

`http` asks for pages and sends data over the internet: online high scores, news
and downloaded levels. The game does not stop while it waits for the answer.

```stonescript trecho
var request = null
?loc.begin
  request = http.Get("https://example.com/news.txt")
?!request.done
  >`1,1,Loading...
:?request.ok
  >`1,1,@request.text@
:
  >`1,1,It failed: @request.status@ @request.error@
```

Ask only once, in `?loc.begin` or when the player taps something. A request
outside a condition would go out again in every frame.

## Asking

| Function | Does |
|---|---|
| `http.Get(address)` | asks for a page |
| `http.Post(address, body)` | sends a text, or another value as [JSON](json.md) |
| `http.Request(method, address, body)` | uses another method: `PUT`, `PATCH`, `DELETE` or `HEAD`. The body is optional |
| `http.Download(address, name)` | keeps the answer in a file |
| `http.Encode(text)` | prepares a text to go in an address: `"a b"` becomes `a%20b` |
| `http.available` | `false` where there is no network, as in the examples of this manual |

All of them, except `Encode`, take headers at the end: a list of names and
values, as `["Accept", "text/plain"]`, or a JSON object.

## The answer

| Use | Value |
|---|---|
| `request.done` | `true` when it ended, well or not |
| `request.ok` | `true` if the site answered with success (status from 200 to 299) |
| `request.status` | the number of the answer, such as 404; 0 if there was no answer |
| `request.text` | the text of the answer |
| `request.error` | what went wrong in the connection, or empty |
| `request.Json()` | the answer as [JSON](json.md); `null` if it is not JSON, and `error` says why |
| `request.Header(name)` | a header of the answer, or `null` |
| `request.Cancel()` | gives up the request |

Being offline does not stop the game: it shows in `error`. A wrong address in the
code stops the script with an error.

## Downloading files

```stonescript trecho
?loc.begin
  http.Download("https://example.com/level2.txt", "level2.txt")
?file.Exists("level2.txt")
  var level = file.Read("level2.txt")
```

The file stays with the [game's data](dados.md), and `file.Read` and `audio.Load`
find it the next time the game runs too. If the game already comes with a file of
the same name, the game's file is used. An error answer does not erase the old
file.

## Limits

- Only `https://` addresses, also when the site redirects (up to 5 times).
- Each request waits up to 30 seconds and receives up to 16 MB.
- Up to 8 requests run at the same time; the others wait for their turn.
- Cookies are not kept. Leaving the game cancels everything.

## Where it works

| Where | How |
|---|---|
| Windows, macOS, Linux and Termux | uses the system's `curl` program, which Windows 10 and macOS already have |
| Android | in the IDE and in the games built. Only games that use `http` ask for the internet permission |
| Browser | only with sites that allow access from other pages (CORS); if not, `error` tells |

## Careful with keys

Whoever gets the game can read everything in it, including passwords and access
keys written in the code. Do not put in the game a key that cannot be public: keep
it in a server of yours, and make the game talk to that server.
