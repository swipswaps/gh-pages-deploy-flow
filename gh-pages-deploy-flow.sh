#!/bin/bash
# Generates the complete GitHub Pages deploy flow

set -e
mkdir -p .github/workflows public ui/src

cat > .github/workflows/deploy.yml << 'EOW'
name: Deploy React App to GitHub Pages
on:
  push:
    branches: [ main ]
  workflow_dispatch:
permissions:
  contents: write
  pages: write
  id-token: write
concurrency:
  group: "pages"
  cancel-in-progress: true
jobs:
  build-and-deploy:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v4
      - uses: actions/setup-node@v4
        with:
          node-version: 20
          cache: 'npm'
          cache-dependency-path: ui/package-lock.json
      - run: npm install
        working-directory: ui
      - run: npm run build
        working-directory: ui
      - run: cp dist/index.html dist/404.html
        working-directory: ui
      - uses: peaceiris/actions-gh-pages@v4
        with:
          github_token: ${{ secrets.GITHUB_TOKEN }}
          publish_dir: ./ui/dist
          publish_branch: gh-pages
          force_orphan: true
          commit_message: "Deploy React app - ${{ github.sha }}"
EOW

cat > public/404.html << 'EOW'
<!DOCTYPE html>
<html><head><meta charset="utf-8" /><title>Redirecting...</title>
<script>
sessionStorage.setItem('redirectPath', window.location.pathname);
window.location.replace(window.location.origin + window.location.pathname + '?');
</script></head><body><p>Redirecting...</p></body></html>
EOW

cat > ui/package.json << 'EOW'
{
  "name": "gh-pages-deploy-flow",
  "version": "0.1.0",
  "type": "module",
  "homepage": "https://swipswaps.github.io/gh-pages-deploy-flow/",
  "scripts": {
    "dev": "vite",
    "build": "vite build",
    "preview": "vite preview",
    "deploy": "vite build && gh-pages -d dist"
  },
  "dependencies": {
    "react": "^18.3.1",
    "react-dom": "^18.3.1",
    "react-router-dom": "^6.26.0"
  },
  "devDependencies": {
    "@vitejs/plugin-react": "^4.3.1",
    "gh-pages": "^6.1.1",
    "vite": "^5.4.0"
  }
}
EOW

cat > ui/package-lock.json << 'EOW'
{"name":"gh-pages-deploy-flow","version":"0.1.0","lockfileVersion":3,"requires":true,"packages":{"":{"name":"gh-pages-deploy-flow","version":"0.1.0","dependencies":{"react":"^18.3.1","react-dom":"^18.3.1","react-router-dom":"^6.26.0"},"devDependencies":{"@vitejs/plugin-react":"^4.3.1","gh-pages":"^6.1.1","vite":"^5.4.0"}}}}
EOW

cat > ui/vite.config.js << 'EOW'
import { defineConfig } from 'vite'
import react from '@vitejs/plugin-react'
const base = process.env.GITHUB_ACTIONS ? '/gh-pages-deploy-flow/' : '/'
export default defineConfig({ plugins: [react()], base: base, build: { outDir: 'dist', assetsDir: 'assets' } })
EOW

cat > ui/index.html << 'EOW'
<!DOCTYPE html><html lang="en"><head><meta charset="UTF-8" /><meta name="viewport" content="width=device-width, initial-scale=1.0" /><title>GitHub Pages Deploy Flow</title></head><body><div id="root"></div><script type="module" src="/src/main.jsx"></script></body></html>
EOW

cat > ui/src/main.jsx << 'EOW'
import React from 'react'
import ReactDOM from 'react-dom/client'
import { BrowserRouter } from 'react-router-dom'
import App from './App.jsx'
import './style.css'
const basename = import.meta.env.BASE_URL || '/'
ReactDOM.createRoot(document.getElementById('root')).render(
  <React.StrictMode><BrowserRouter basename={basename}><App /></BrowserRouter></React.StrictMode>
)
EOW

cat > ui/src/App.jsx << 'EOW'
import React from 'react'
import { Routes, Route, Link } from 'react-router-dom'
function Home() { return <div><h1>Home</h1><p>Welcome to the GitHub Pages Deploy Flow.</p></div> }
function About() { return <div><h1>About</h1><p>This template automates React + Vite deployment to GitHub Pages.</p></div> }
function App() {
  return <div className="container">
    <header><h1>GitHub Pages Deploy Flow</h1><nav><Link to="/">Home</Link> | <Link to="/about">About</Link></nav><hr /></header>
    <main><Routes><Route path="/" element={<Home />} /><Route path="/about" element={<About />} /></Routes></main>
    <footer><p>Deployed via peaceiris/actions-gh-pages</p></footer>
  </div>
}
export default App
EOW

cat > ui/src/style.css << 'EOW'
* { box-sizing: border-box; }
body { margin: 0; font-family: system-ui, sans-serif; background: #f6f8fa; color: #24292f; }
.container { max-width: 900px; margin: 0 auto; padding: 1rem 2rem; background: white; min-height: 100vh; box-shadow: 0 0 10px rgba(0,0,0,0.05); }
header { text-align: center; padding-bottom: 0.5rem; }
header h1 { font-size: 2rem; }
nav a { color: #0969da; text-decoration: none; margin: 0 0.5rem; }
nav a:hover { text-decoration: underline; }
hr { border: 0; border-top: 1px solid #d0d7de; margin: 1rem 0; }
footer { margin-top: 2rem; text-align: center; font-size: 0.9rem; color: #57606a; border-top: 1px solid #d0d7de; padding-top: 1rem; }
EOW

cat > .gitignore << 'EOW'
node_modules/
dist/
build/
*.local
.env*
logs/
*.log
.vscode/
.idea/
.DS_Store
EOW

cat > .nojekyll << 'EOW'
# Disable Jekyll
EOW

cat > setup.sh << 'EOW'
#!/bin/bash
set -e
REPO="${1:-swipswaps/gh-pages-deploy-flow}"
USERNAME="${2:-swipswaps}"
PAGES_URL="https://${USERNAME}.github.io/$(basename $REPO)/"
echo "🔐 Checking GitHub auth..."
if ! gh auth status &>/dev/null; then echo "❌ Not logged in."; exit 1; fi
echo "📡 Checking if gh-pages branch exists..."
if ! git ls-remote --exit-code origin gh-pages &>/dev/null; then
  echo "⚙️ Creating gh-pages branch..."
  CURRENT_BRANCH=$(git branch --show-current)
  git checkout --orphan gh-pages
  git rm -rf .
  git commit --allow-empty -m "Initial gh-pages branch"
  git push origin gh-pages
  git checkout "$CURRENT_BRANCH"
fi
echo "📡 Enabling GitHub Pages..."
if ! gh api repos/$REPO/pages &>/dev/null; then
  echo '{"build_type":"legacy","source":{"branch":"gh-pages","path":"/"}}' | gh api repos/$REPO/pages -X POST --input -
fi
echo "⏳ Waiting for site at $PAGES_URL"
max=60; attempt=0
while [ $attempt -lt $max ]; do
  attempt=$((attempt+1))
  code=$(curl -s -o /dev/null -w "%{http_code}" "$PAGES_URL" || echo "000")
  if [ "$code" = "200" ]; then echo "✅ Site live!"; break; fi
  echo "   Attempt $attempt/$max: HTTP $code – waiting..."
  sleep 5
done
if [ $attempt -ge $max ]; then echo "⚠️ Timeout. Check actions."; else echo "🌐 Opening..."; xdg-open "$PAGES_URL" 2>/dev/null || open "$PAGES_URL" 2>/dev/null || echo "Open $PAGES_URL"; fi
EOW
chmod +x setup.sh

cat > README.md << 'EOW'
# GitHub Pages Deploy Flow

A reusable workflow for deploying React (Vite) apps to GitHub Pages.

**Files**: `.github/workflows/deploy.yml`, `public/404.html`, `ui/` (React app), `.gitignore`, `.nojekyll`, `setup.sh`.

**Usage**:
1. Copy files into your project.
2. Update `vite.config.js` base path and `setup.sh` repo name.
3. Commit and push.
4. Run `./setup.sh`.

**Citations**: peaceiris/actions-gh-pages, GitHub Pages API, Vite deploy guide.
EOW

echo "✅ All files generated."
