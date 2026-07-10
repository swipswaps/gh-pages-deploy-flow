#!/bin/bash
# setup.sh – One‑click GitHub Pages setup: creates branch, enables Pages, waits, opens site
# Usage: ./setup.sh [repo] [username]
# Citations: Pages API [reference:21], peaceiris/actions-gh-pages best practices [reference:22]

set -e

REPO="${1:-swipswaps/gh-pages-deploy-flow}"
USERNAME="${2:-swipswaps}"
PAGES_URL="https://${USERNAME}.github.io/$(basename $REPO)/"

echo "🔐 Checking GitHub authentication..."
if ! gh auth status &>/dev/null; then
  echo "❌ Not logged in to GitHub CLI. Please run 'gh auth login' first."
  exit 1
fi

echo "📡 Checking if gh-pages branch exists remotely..."
if git ls-remote --exit-code origin gh-pages &>/dev/null; then
  echo "✅ gh-pages branch already exists."
else
  echo "⚙️  gh-pages branch does not exist. Creating it..."
  CURRENT_BRANCH=$(git branch --show-current)
  git checkout --orphan gh-pages
  git rm -rf .
  git commit --allow-empty -m "Initial gh-pages branch"
  git push origin gh-pages
  git checkout "$CURRENT_BRANCH"
  echo "✅ gh-pages branch created and pushed."
fi

echo "📡 Checking GitHub Pages status for $REPO..."
if gh api repos/$REPO/pages &>/dev/null; then
  echo "✅ GitHub Pages is already enabled."
else
  echo "⚙️  GitHub Pages not enabled. Enabling via API..."
  # Correct JSON payload: source as object, not string [reference:23]
  echo '{"build_type":"legacy","source":{"branch":"gh-pages","path":"/"}}' | \
    gh api repos/$REPO/pages -X POST --input -
  echo "✅ Pages enabled. First build may take a minute."
fi

echo "⏳ Waiting for site to become available at $PAGES_URL"
max_attempts=60
attempt=0
while [ $attempt -lt $max_attempts ]; do
  attempt=$((attempt + 1))
  http_code=$(curl -s -o /dev/null -w "%{http_code}" "$PAGES_URL" || echo "000")
  if [ "$http_code" = "200" ]; then
    echo "✅ Site is live! (HTTP 200)"
    break
  else
    echo "   Attempt $attempt/$max_attempts: HTTP $http_code – waiting..."
    sleep 5
  fi
done

if [ $attempt -ge $max_attempts ]; then
  echo "⚠️  Timeout waiting for site. It may still be building."
  echo "   Check progress at: https://github.com/$REPO/actions"
  echo "   Or visit: $PAGES_URL"
else
  echo "🌐 Opening site in your browser..."
  if command -v xdg-open &>/dev/null; then
    xdg-open "$PAGES_URL"
  elif command -v open &>/dev/null; then
    open "$PAGES_URL"
  else
    echo "   Please open: $PAGES_URL"
  fi
fi
