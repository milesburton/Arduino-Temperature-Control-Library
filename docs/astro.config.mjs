// @ts-check
import { defineConfig } from 'astro/config';
import starlight from '@astrojs/starlight';

export default defineConfig({
	output: 'static',
	base: '/Arduino-Temperature-Control-Library',
	integrations: [
		starlight({
			title: 'DallasTemperature',
			description: 'Arduino library for Maxim DS18B20 and compatible 1-Wire temperature sensors.',
			favicon: '/favicon.ico',
			customCss: ['./src/styles/custom.css'],
			head: [
				{
					tag: 'script',
					attrs: { 'is:inline': true },
					content: `if (!localStorage.getItem('starlight-theme')) { localStorage.setItem('starlight-theme', 'dark'); }`,
				},
				{
					tag: 'script',
					attrs: { type: 'module' },
					content: `
            import mermaid from "https://cdn.jsdelivr.net/npm/mermaid@11/dist/mermaid.esm.min.mjs";

            function resolveTheme() {
              const attr = document.documentElement.dataset.theme;
              if (attr === "light") return "default";
              if (attr === "dark") return "dark";
              return matchMedia("(prefers-color-scheme: dark)").matches ? "dark" : "default";
            }

            function configure() {
              mermaid.initialize({
                startOnLoad: false,
                theme: resolveTheme(),
                securityLevel: "loose",
                flowchart: { htmlLabels: true },
              });
            }
            configure();

            function extractMermaidSource(pre) {
              const lineNodes = pre.querySelectorAll(".ec-line .code");
              if (lineNodes.length > 0) {
                return Array.from(lineNodes)
                  .map((line) => (line.textContent ?? "").replace(/\\u00a0/g, " "))
                  .join("\\n")
                  .trim();
              }
              const code = pre.querySelector("code");
              return (code?.textContent ?? "").replace(/\\u00a0/g, " ").trim();
            }

            const sources = new WeakMap();

            document.querySelectorAll('pre[data-language="mermaid"]').forEach((pre) => {
              const source = extractMermaidSource(pre);
              if (!source) return;
              const figure = pre.closest("figure") || pre.closest(".expressive-code") || pre;
              const div = document.createElement("div");
              div.classList.add("mermaid");
              div.textContent = source;
              sources.set(div, source);
              figure.replaceWith(div);
            });
            await mermaid.run();

            async function rerenderAll() {
              configure();
              const nodes = document.querySelectorAll(".mermaid");
              for (const node of nodes) {
                const src = sources.get(node);
                if (!src) continue;
                node.removeAttribute("data-processed");
                node.innerHTML = src;
              }
              await mermaid.run({ nodes });
            }

            const observer = new MutationObserver((mutations) => {
              for (const m of mutations) {
                if (m.type === "attributes" && m.attributeName === "data-theme") {
                  rerenderAll();
                  return;
                }
              }
            });
            observer.observe(document.documentElement, { attributes: true });
          `,
				},
			],
			sidebar: [
				{ label: 'Overview', slug: 'index' },
				{ label: "Beginner's Guide", slug: 'beginners-guide' },
				{ label: 'Getting Started', slug: 'getting-started' },
				{
					label: 'Wiring',
					items: [
						{ label: 'Arduino Uno / Nano', slug: 'wiring/arduino-uno' },
						{ label: 'ESP32', slug: 'wiring/esp32' },
					],
				},
				{ label: 'API Reference', slug: 'api' },
				{ label: 'Examples', slug: 'examples' },
				{ label: 'Advanced', slug: 'advanced' },
				{ label: 'Troubleshooting', slug: 'troubleshooting' },
				{ label: 'Contributing & Testing', slug: 'contributing' },
			],
		}),
	],
});
