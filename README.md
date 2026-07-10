# GitHub Pages Deploy Flow

A production‑ready, battle‑tested workflow for deploying React (Vite) apps to GitHub Pages with zero friction.

## What This Does

1. Creates a `gh-pages` branch if it doesn't exist.
2. Enables GitHub Pages via the API, pointing to that branch.
3. Builds your React app using Vite.
4. Deploys the build to the `gh-pages` branch using `peaceiris/actions-gh-pages`.
5. Waits for the site to become available and opens it in your browser.

## Files

| File | Purpose |
|------|---------|
| `.github/workflows/deploy.yml` | GitHub Actions workflow – builds, adds SPA fallback, deploys. |
| `public/404.html` | SPA routing fallback – restores deep links on GitHub Pages.[reference:24] |
| `ui/package.json` | Project dependencies and deploy script.[reference:25] |
| `ui/vite.config.js` | Conditional base path for GitHub Pages.[reference:26] |
| `ui/src/main.jsx` | React Router with basename.[reference:27] |
| `setup.sh` | One‑click script that sets up the branch, enables Pages, and waits. |
| `.nojekyll` | Disables Jekyll processing. |
| `.gitignore` | Excludes build artifacts and dependencies. |

## Site Map

gh-pages-deploy-flow/
├── .github/workflows/deploy.yml
├── public/404.html
├── ui/
│ ├── src/
│ │ ├── App.jsx
│ │ ├── main.jsx
│ │ └── style.css
│ ├── index.html
│ ├── package.json
│ ├── package-lock.json
│ └── vite.config.js
├── .gitignore
├── .nojekyll
├── setup.sh
└── README.md


## Usage

### 1. Copy this flow into your project

```bash
cp -r gh-pages-deploy-flow/* /path/to/your/project/

2. Update the repo name in vite.config.js and setup.sh

Edit the base path in vite.config.js and the default REPO in setup.sh.
3. Commit and push
bash

git add .
git commit -m "Add GitHub Pages deploy flow"
git push origin main

4. Run the setup script
bash

./setup.sh

5. The GitHub Action will build and deploy on every push
Citations

    SPA fallback: Copy index.html to 404.html for GitHub Pages deep linking.

    Concurrency control: Prevent parallel deployments colliding.

    Conditional base path: Detect GITHUB_ACTIONS environment.

    peaceiris/actions-gh-pages: Direct deployment to gh-pages branch.

    Permissions: contents: write required to push to branches.

    GitHub Pages API: Enable Pages via POST /repos/{owner}/{repo}/pages.

    BrowserRouter basename: Required for React Router on GitHub Pages.

License

MIT – use it anywhere.
