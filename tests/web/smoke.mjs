// Opens a game page made with `mindstone build` (from tests/bundle) in
// Chromium and checks that it ran: no page errors, and the script's
// storage.Set reached IndexedDB. Usage: node smoke.mjs page.html [shot.png]
import { chromium } from "playwright";
import { pathToFileURL } from "node:url";

const [page_path, shot] = process.argv.slice(2);
const browser = await chromium.launch();
const page = await browser.newPage({ viewport: { width: 960, height: 600 } });
const errors = [];
page.on("pageerror", (e) => errors.push(e.message));
page.on("console", (m) => { if (m.type() === "error" || m.type() === "warning") errors.push(m.text()); });
await page.goto(pathToFileURL(page_path).href);

let saved = [];
for (let i = 0; i < 40 && !saved.some((k) => k.endsWith("bundle__main.ss.txt")); i++) {
  await page.waitForTimeout(250);
  saved = await page.evaluate(async () => {
    const names = (await indexedDB.databases()).map((d) => d.name);
    if (!names.includes("/storage")) return [];
    return new Promise((ok) => {
      const req = indexedDB.open("/storage");
      req.onsuccess = () => {
        try {
          const r = req.result.transaction("FILE_DATA").objectStore("FILE_DATA").getAllKeys();
          r.onsuccess = () => ok(r.result);
        } catch (e) { ok([]); }
      };
      req.onerror = () => ok([]);
    });
  });
}
if (shot) await page.screenshot({ path: shot });
await browser.close();
console.log("storage:", JSON.stringify(saved));
if (errors.length) console.log("page errors:\n" + errors.join("\n"));
if (errors.length || !saved.some((k) => k.endsWith("bundle__main.ss.txt"))) process.exit(1);
console.log("the web game ran");
