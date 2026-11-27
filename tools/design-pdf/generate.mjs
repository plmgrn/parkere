import { readFile, mkdir, writeFile } from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';
import MarkdownIt from 'markdown-it';
import puppeteer from 'puppeteer';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../..');
const input = path.resolve(process.argv[2] ?? path.join(root, 'docs/design-document.md'));
const output = path.resolve(process.argv[3] ?? path.join(root, 'generated/design-document.pdf'));

async function main() {
  if (input === output) {
    throw new Error('Input and output paths must be different');
  }
  const markdown = await readFile(input, 'utf8');
  const md = new MarkdownIt({ html: false, linkify: true });
  const renderFence = md.renderer.rules.fence;
  let diagramCount = 0;
  md.renderer.rules.fence = (tokens, index, options, env, self) => {
    const token = tokens[index];
    if (token.info.trim().split(/\s+/)[0] !== 'mermaid') {
      return renderFence(tokens, index, options, env, self);
    }
    diagramCount++;
    return `<div class="diagram" data-diagram="${diagramCount}">${md.utils.escapeHtml(token.content)}</div>\n`;
  };

  const html = `<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<base href="${pathToFileURL(path.dirname(input) + path.sep).href}">
<style>
  @page { size: A4; margin: 16mm 17mm; }
  body { font: 10pt/1.45 Arial, sans-serif; color: #222; overflow-wrap: anywhere; }
  h1, h2, h3, h4 { line-height: 1.2; break-after: avoid; }
  h1 { font-size: 21pt; } h2 { font-size: 16pt; } h3 { font-size: 13pt; }
  h4 { font-size: 11pt; }
  p, li { orphans: 3; widows: 3; }
  a { color: #174e7a; }
  table { width: 100%; border-collapse: collapse; font-size: 8pt; }
  th, td { border: 1px solid #aaa; padding: 4px; text-align: left; vertical-align: top; }
  tr, img, pre, .diagram { break-inside: avoid; }
  pre { white-space: pre-wrap; background: #f4f4f4; padding: 8px; }
  code { font-size: 0.9em; }
  img, .diagram svg { max-width: 100%; height: auto; }
  .diagram { text-align: center; margin: 1em 0; }
  .diagram svg { max-height: 225mm; }
</style></head><body>${md.render(markdown)}</body></html>`;

  const browser = await puppeteer.launch({
    headless: true,
    args: process.env.CI ? ['--no-sandbox', '--disable-setuid-sandbox'] : []
  });
  try {
    const page = await browser.newPage();
    await page.setContent(html, { waitUntil: 'load' });
    await page.addScriptTag({ path: path.join(root, 'tools/design-pdf/node_modules/mermaid/dist/mermaid.min.js') });
    const rendered = await page.evaluate(async () => {
      mermaid.initialize({
        startOnLoad: false,
        securityLevel: 'strict',
        look: 'classic',
        flowchart: { htmlLabels: false }
      });
      const diagrams = document.querySelectorAll('.diagram');
      for (const diagram of diagrams) {
        const number = diagram.dataset.diagram;
        try {
          const { svg } = await mermaid.render(`diagram-${number}`, diagram.textContent);
          diagram.innerHTML = svg;
        } catch (error) {
          throw new Error(`Mermaid diagram ${number}: ${error.message}`);
        }
      }
      await document.fonts.ready;
      return diagrams.length;
    });
    if (rendered !== diagramCount) {
      throw new Error(`Expected ${diagramCount} diagrams, rendered ${rendered}`);
    }
    const pdf = await page.pdf({ format: 'A4', printBackground: true, preferCSSPageSize: true });
    await mkdir(path.dirname(output), { recursive: true });
    await writeFile(output, pdf);
    console.log(`Generated ${output} with ${rendered} Mermaid diagrams`);
  } finally {
    await browser.close();
  }
}

main().catch((error) => {
  console.error(`PDF conversion failed: ${error.stack || error.message}`);
  process.exitCode = 1;
});
