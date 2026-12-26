// Opens the manual's site (site/main.ss built for the web) in Chromium and
// uses it: search, menu, history, a link to a section, the phone layout and
// the other languages.
// What the pages look like is not checked here, but screenshots are saved.
// Usage: node site.mjs site.html [folder for screenshots]
import { chromium } from "playwright";
import { pathToFileURL } from "node:url";

const [file, shots] = process.argv.slice(2);
const base = pathToFileURL(file).href;
const browser = await chromium.launch();
const problems = [];

async function open(path, viewport, locale = "pt-BR") {
  const phone = viewport.width < 600;
  const context = await browser.newContext({ viewport, locale, isMobile: phone, hasTouch: phone, deviceScaleFactor: phone ? 2 : 1 });
  const page = await context.newPage();
  page.on("pageerror", (e) => problems.push(e.message));
  page.on("console", (m) => { if (["error", "warning"].includes(m.type())) problems.push(m.text()); });
  await page.goto(base + path);
  await page.waitForFunction(() => document.title.includes("·") || document.title.includes(":"), null, { timeout: 20000 });
  await page.waitForTimeout(1500);  // the search index fills in while the page shows
  return page;
}
async function expect(page, what, path) {
  try {
    await page.waitForFunction((p) => decodeURIComponent(location.hash) === p, path, { timeout: 5000 });
    console.log("ok: " + what);
  } catch (e) {
    problems.push(`${what}: esperava ${path}, está em ${decodeURIComponent(new URL(page.url()).hash)}`);
  }
}
const shot = (page, name) => shots && page.screenshot({ path: `${shots}/${name}.png` });

async function desktop() {
  const page = await open("", { width: 1280, height: 800 });
  await shot(page, "capa");
  await page.keyboard.press("/");
  await page.waitForTimeout(300);
  await page.keyboard.type("arco-iris", { delay: 50 });
  await page.waitForTimeout(300);
  await shot(page, "busca");
  await page.keyboard.press("Enter");
  await expect(page, "busca", "#/desenho/cores");
  await page.waitForTimeout(600);
  await shot(page, "secao");
  await page.mouse.click(60, 281);  // the menu: Laços; one row (16) lower for each page added above it
  await expect(page, "menu", "#/lacos");
  await page.goBack();
  await expect(page, "voltar", "#/desenho/cores");
  await page.goForward();
  await expect(page, "avançar", "#/lacos");
  await page.waitForTimeout(300);
  await page.keyboard.press("ArrowRight");
  await expect(page, "próxima página", "#/funcoes");
}

async function phone() {
  const page = await open("#/referencia-ui/button", { width: 390, height: 844 });
  await shot(page, "celular");
  await page.touchscreen.tap(260, 15);  // Buscar
  await page.waitForTimeout(500);
  if (await page.evaluate(() => document.activeElement.id) !== "typing") problems.push("a busca não abriu o teclado do celular");
  await page.keyboard.insertText("lacos");
  await page.waitForTimeout(400);
  await shot(page, "celular-busca");
  await page.touchscreen.tap(100, 127);  // the first result
  await expect(page, "busca no celular", "#/lacos");
}

// Opens in the browser's language, and the button at the top changes it.
async function languages() {
  const page = await open("", { width: 1280, height: 800 }, "ru-RU");
  if (!(await page.title()).includes("руководство")) problems.push("não abriu em russo: " + await page.title());
  await shot(page, "capa-ru");
  await page.goto(base + "#/en/desenho/colors");
  await page.waitForFunction(() => document.title.startsWith("Drawing"), null, { timeout: 5000 });
  await page.waitForTimeout(600);
  await shot(page, "ingles");
  await page.mouse.click(1200, 12);  // English ▼
  await page.waitForTimeout(400);
  await shot(page, "idiomas");
  await page.mouse.click(1200, 88);  // Español
  await expect(page, "troca de idioma", "#/es/desenho");
  await page.goto(base + "#/instalacao");
  await page.waitForFunction(() => document.title.startsWith("Instalación"), null, { timeout: 5000 });
  await page.waitForTimeout(600);
  await shot(page, "baixar-es");
}

await Promise.all([desktop(), phone(), languages()]);
await browser.close();
if (problems.length) {
  console.log(problems.join("\n"));
  process.exit(1);
}
console.log("the site works");
