# GitHub Pages Deploy Flow

A reusable workflow for deploying React (Vite) apps to GitHub Pages.

**Files**: `.github/workflows/deploy.yml`, `public/404.html`, `ui/` (React app), `.gitignore`, `.nojekyll`, `setup.sh`.

**Usage**:
1. Copy files into your project.
2. Update `vite.config.js` base path and `setup.sh` repo name.
3. Commit and push.
4. Run `./setup.sh`.

**Citations**: peaceiris/actions-gh-pages, GitHub Pages API, Vite deploy guide.
