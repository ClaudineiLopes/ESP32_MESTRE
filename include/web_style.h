#pragma once

#include <Arduino.h>

// Folha de estilos embutida no firmware para renderizar o painel web.
// Ela define layout, cores, estados dos switches e comportamento responsivo.
const char WEB_STYLE[] PROGMEM = R"rawliteral(
:root {
  color-scheme: light;
  font-family: system-ui, -apple-system, "Segoe UI", sans-serif;
  color: #202630;
  background: #f3f5f8;
  font-synthesis: none;
  text-rendering: optimizeLegibility;
}

* { box-sizing: border-box; }
body { margin: 0; min-width: 320px; background: #f3f5f8; }
button, input { font: inherit; }
.page { width: min(100% - 32px, 920px); margin: 0 auto; padding: 32px 0; }
.page-header { margin-bottom: 20px; }
.eyebrow { margin: 0 0 6px; color: #526579; font-size: .82rem; font-weight: 700; letter-spacing: .08em; text-transform: uppercase; }
h1 { margin: 0; font-size: clamp(1.55rem, 5vw, 2.2rem); line-height: 1.15; }
.subtitle { margin: 8px 0 0; color: #596574; }
.feedback { min-height: 1.5em; margin: 12px 0; color: #34495e; }
.feedback.error { color: #a3212a; }
.card { margin: 16px 0; padding: clamp(16px, 4vw, 24px); border: 1px solid #dfe4ea; border-radius: 18px; background: #fff; box-shadow: 0 5px 18px rgb(22 34 48 / 5%); }
.card-header { display: flex; justify-content: space-between; align-items: center; gap: 12px; padding-bottom: 14px; border-bottom: 1px solid #e8ebef; }
h2 { margin: 0; font-size: 1.15rem; }
.module-ip { margin: 4px 0 0; color: #657181; font-size: .88rem; }
.badge { flex: 0 0 auto; padding: 6px 11px; border-radius: 999px; background: #fce9e9; color: #9c252b; font-size: .78rem; font-weight: 750; }
.badge.online { background: #e5f4e9; color: #176b38; }
.device-list { display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); column-gap: 24px; }
.device-row { display: flex; min-width: 0; min-height: 68px; align-items: center; justify-content: space-between; gap: 12px; border-bottom: 1px solid #edf0f3; }
.device-meta { min-width: 0; }
.room { display: block; color: #657181; font-size: .76rem; font-weight: 650; }
.device-name { display: block; overflow-wrap: anywhere; font-weight: 600; }
.pin { margin-left: 5px; color: #7a8491; font-size: .72rem; font-weight: 400; }
.device-control { display: flex; flex: 0 0 auto; align-items: center; gap: 10px; }
.state { min-width: 68px; color: #596574; font-size: .78rem; text-align: right; }
.switch { position: relative; display: inline-flex; width: 64px; height: 48px; align-items: center; justify-content: center; cursor: pointer; touch-action: manipulation; }
.switch input { position: absolute; z-index: 1; width: 100%; height: 100%; margin: 0; opacity: 0; cursor: inherit; }
.slider { position: relative; width: 52px; height: 30px; border: 2px solid #727d89; border-radius: 999px; background: #e5e9ee; transition: background-color .18s ease, border-color .18s ease; pointer-events: none; }
.slider::before { position: absolute; top: 5px; left: 5px; width: 16px; height: 16px; border-radius: 50%; background: #596574; content: ""; transition: transform .18s ease, background-color .18s ease; }
.switch input:checked + .slider { border-color: #145b91; background: #145b91; }
.switch input:checked + .slider::before { transform: translateX(22px); background: #fff; }
.switch input:focus-visible + .slider { outline: 3px solid #e49a24; outline-offset: 3px; }
.switch input:disabled + .slider { border-color: #c3c9d0; background: #eceff2; opacity: .7; }
.switch input:disabled + .slider::before { background: #89929d; }
.pulse-button { min-height: 40px; padding: 8px 12px; border: 1px solid #145b91; border-radius: 8px; background: #145b91; color: #fff; cursor: pointer; touch-action: manipulation; }
.pulse-button:focus-visible { outline: 3px solid #e49a24; outline-offset: 3px; }
.pulse-button:disabled { border-color: #c3c9d0; background: #eceff2; color: #596574; cursor: not-allowed; }
.footer { padding: 18px 0 4px; color: #657181; font-size: .82rem; text-align: center; }

@media (max-width: 600px) {
  .page { width: min(100% - 24px, 480px); padding: 22px 0; }
  .device-list { grid-template-columns: 1fr; }
  .card { border-radius: 14px; }
  .device-row { min-height: 64px; }
}

@media (prefers-reduced-motion: reduce) {
  *, *::before, *::after { scroll-behavior: auto !important; transition-duration: .01ms !important; }
}
)rawliteral";
