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
