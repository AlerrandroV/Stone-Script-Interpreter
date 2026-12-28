// Run by run.cmake against server.py, whose port is in porta.txt.
var site = "https://localhost:" + file.Read("porta.txt")
config.width = 150
var names = ["get", "post", "patch", "head", "gone", "loop", "plain", "other", "same", "none"]
var r = []
?loc.begin
  r.Add(http.Get(site + "/a?b=[1]", ["X-Key", "k"]))
  r.Add(http.Post(site + "/p", ["é"]))
  r.Add(http.Request("PATCH", site + "/p", "x"))
  r.Add(http.Request("HEAD", site + "/h"))
  r.Add(http.Get(site + "/404"))
  r.Add(http.Get(site + "/loop"))
  r.Add(http.Get(site + "/plain"))
  r.Add(http.Get(site + "/other", ["Authorization", "segredo"]))
  r.Add(http.Get(site + "/s", ["Authorization", "segredo"]))
  r.Add(http.Get("https://localhost:1/"))
var left
left = 0
for q : r
  ?!q.done
    left++
?left = 0
  for i = 0..9
    var q
    q = r[i]
    >`0,@i@,@names[i]@|@q.ok@|@q.status@|@q.Header("x-site")@|@q.text@|@q.error@|
  loc.Leave()
