import { defineConfig } from 'vite'
import react from '@vitejs/plugin-react'

// Conditional base path: uses repo name when running on GitHub Actions [reference:18]
// For user/org pages (.github.io), set base: '/' manually
const base = process.env.GITHUB_ACTIONS ? '/gh-pages-deploy-flow/' : '/'

export default defineConfig({
  plugins: [react()],
  base: base,
  build: {
    outDir: 'dist',
    assetsDir: 'assets',
  }
})
