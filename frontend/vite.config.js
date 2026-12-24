import { copyFileSync, mkdirSync } from 'node:fs'
import { defineConfig } from 'vite'
import react from '@vitejs/plugin-react'

// Only the browser runtime and its matching binary should be publicly served.
const wasmDir = new URL('./public/wasm/', import.meta.url)
mkdirSync(wasmDir, { recursive: true })
for (const file of ['web.browser.js', 'web.wasm']) {
  copyFileSync(new URL(`../backend/wasm/dist/${file}`, import.meta.url), new URL(file, wasmDir))
}

export default defineConfig({
  plugins: [react()],
})
