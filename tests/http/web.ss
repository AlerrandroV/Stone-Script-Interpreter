// Run by tests/web/http.mjs, which answers as https://site.test. What it
// found goes in the title of the page.
var r = []
var S = "https://site.test"
?loc.begin
  r.Add(http.Get(S + "/get?a=[1]", ["X-Key", "k"]))
  r.Add(http.Post(S + "/post", ["é"]))
  r.Add(http.Get(S + "/404"))
  r.Add(http.Get(S + "/nocors"))
  r.Add(http.Get(S + "/big"))
  r.Add(http.Get(S + "/hang"))
  r.Add(http.Download(S + "/get", "f.txt"))
?time = 30
  r[5].Cancel()
var t
t = "" + http.available
for q : r
  t = t + "|" + q.done + " " + q.ok + " " + q.status + " " + q.Header("X-Site") + " " + q.text + " " + q.error
?file.Exists("f.txt")
  t = t + "|" + file.Read("f.txt")
config.title = t
