// Opens a game page made from tests/http/web.ss in Chromium, and answers for
// the site it talks to.
// Usage: node http.mjs page.html
import { chromium } from "playwright";
import { pathToFileURL } from "node:url";

const browser = await chromium.launch();
const page = await browser.newPage();
const errors = [];
page.on("pageerror", (e) => errors.push(e.message));
const open = { "access-control-allow-origin": "*", "access-control-allow-headers": "*", "access-control-expose-headers": "X-Site", "X-Site": "sim" };
let hanging = 0, stopped = 0;
page.on("requestfailed", (q) => { stopped += q.url().endsWith("/hang"); });
await page.route("https://site.test/**", async (route) => {
  const q = route.request(), path = new URL(q.url()).pathname, h = q.headers();
  if (path === "/hang") return void hanging++;
  if (path === "/404") return route.fulfill({ status: 404, headers: open, body: "nada" });
  if (path === "/nocors") return route.fulfill({ status: 200, headers: { "access-control-allow-origin": "https://other.test" }, body: "x" });
  if (path === "/big") return route.fulfill({ status: 200, headers: open, body: "x".repeat(17 << 20) });
  return route.fulfill({ status: 200, headers: open,
    body: [q.method(), new URL(q.url()).search, h["x-key"], h["content-type"], h.cookie, q.postData()].join(",") });
});
await page.goto(pathToFileURL(process.argv[2]).href);
const want = [
  "true",
  "true true 200 sim GET,?a=[1],k,,, ",
  'true true 200 sim POST,,,application/json,,["é"] ',
  "true false 404 sim nada ",
  "true false 0 null  sem conexão com o site, ou ele não permite o acesso de outras páginas (CORS)",
  "true false 0 null  a resposta passa de 16 MB",
  "true false 0 null  cancelado",
  "true true 200 sim  ",
  "GET,,,,,",
].join("|").replace(/ +/g, " ");  // as the browser shows a title
let title = "";
for (let i = 0; i < 60 && title !== want; i++) {
  await page.waitForTimeout(250);
  title = await page.title();
}
if (title !== want) errors.push(`got  ${title}\nwant ${want}`);
if (hanging !== 1 || stopped !== 1) errors.push(`the cancelled request: ${hanging} started, ${stopped} stopped`);
await browser.close();
if (errors.length) {
  console.log(errors.join("\n"));
  process.exit(1);
}
console.log("the page uses the network");
