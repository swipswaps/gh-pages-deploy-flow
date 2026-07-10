import { defineConfig } from 'vite'
import react from '@vitejs/plugin-react'
const base = process.env.GITHUB_ACTIONS ? '/gh-pages-deploy-flow/' : '/'
export default defineConfig({ plugins: [react()], base: base, build: { outDir: 'dist', assetsDir: 'assets' } })
