#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
NOTES=""
DRAFT=0
ALLOW_DIRTY=0
TAG=""

usage() {
  cat << 'EOF'
Usage: ./scripts/release.sh <tag> [options]

Build scribe-2025-features from scratch, push main and <tag> to origin,
and publish a GitHub Release with dist/scribe-2025-features-<tag>.zip and dist/SHA256SUMS.txt.

Example:
  ./scripts/release.sh v2.0.0-r23 --notes "Scribe 2025 features release"

Options:
  --notes <text>   Release notes body
  --draft          Create the GitHub Release as a draft
  --allow-dirty    Allow running with uncommitted local changes
  -h, --help       Show this help message
EOF
}

while [ "$#" -gt 0 ]; do
  case "$1" in
    --notes)
      [ "$#" -ge 2 ] || { echo "ERROR: --notes requires an argument" >&2; exit 1; }
      NOTES="$2"
      shift 2
      ;;
    --draft)
      DRAFT=1
      shift
      ;;
    --allow-dirty)
      ALLOW_DIRTY=1
      shift
      ;;
    -h|--help)
      usage
      exit 0
      ;;
    -*)
      echo "ERROR: Unknown option: $1" >&2
      usage >&2
      exit 1
      ;;
    *)
      if [ -n "$TAG" ]; then
        echo "ERROR: Unexpected extra argument: $1" >&2
        exit 1
      fi
      TAG="$1"
      shift
      ;;
  esac
done

if [ -z "$TAG" ]; then
  usage >&2
  exit 1
fi

cd "$ROOT_DIR"

if [ "$ALLOW_DIRTY" -ne 1 ] && [ -n "$(git status --porcelain)" ]; then
  echo "ERROR: Working tree has uncommitted changes. Commit/stash first or pass --allow-dirty." >&2
  exit 1
fi

"$ROOT_DIR/scripts/build.sh" --clean --version "$TAG"

ZIP_FILE="$ROOT_DIR/dist/scribe-2025-features-${TAG}.zip"
SHA_FILE="$ROOT_DIR/dist/SHA256SUMS.txt"

if ! git rev-parse -q --verify "refs/tags/$TAG" >/dev/null; then
  git tag -a "$TAG" -m "Release $TAG"
fi

BRANCH="$(git rev-parse --abbrev-ref HEAD)"
echo "=== Pushing $BRANCH and tag $TAG to origin ==="
git -c http.version=HTTP/1.1 push origin "$BRANCH" "$TAG"

if command -v gh >/dev/null 2>&1; then
  echo "=== Publishing GitHub Release via gh CLI ==="
  DRAFT_FLAG=""
  if [ "$DRAFT" -eq 1 ]; then
    DRAFT_FLAG="--draft"
  fi
  if gh release view "$TAG" >/dev/null 2>&1; then
    gh release upload "$TAG" "$ZIP_FILE" "$SHA_FILE" --clobber
  else
    gh release create "$TAG" "$ZIP_FILE" "$SHA_FILE" \
      --title "Scribe2025UI $TAG" \
      --notes "${NOTES:-Release $TAG}" \
      $DRAFT_FLAG
  fi
else
  echo "=== Publishing GitHub Release via GitHub REST API ==="
  python3 - "$TAG" "$NOTES" "$DRAFT" "$ZIP_FILE" "$SHA_FILE" << 'PY'
import json, re, subprocess, sys, urllib.error, urllib.parse, urllib.request
from pathlib import Path

tag, notes, draft_str, zip_path_s, sha_path_s = sys.argv[1:6]
draft = draft_str == "1"
zip_path = Path(zip_path_s)
sha_path = Path(sha_path_s)

remote_url = subprocess.check_output(["git", "remote", "get-url", "origin"], text=True).strip()
m = re.search(r"github\.com[:/]([^/]+)/([^/.]+?)(?:\.git)?$", remote_url)
if not m:
    raise SystemExit(f"Could not parse GitHub owner/repo from origin URL: {remote_url}")
owner, repo = m.group(1), m.group(2)

cred = subprocess.check_output(
    ["git", "credential", "fill"],
    input="protocol=https\nhost=github.com\n\n",
    text=True,
)
token = None
for line in cred.splitlines():
    if line.startswith("password="):
        token = line.split("=", 1)[1]
        break
if not token:
    raise SystemExit("GitHub credentials not found in git credential helper; install gh CLI or sign in.")

def api_req(url, method="GET", data=None, content_type="application/json"):
    headers = {
        "Authorization": f"token {token}",
        "Accept": "application/vnd.github+json",
    }
    if content_type:
        headers["Content-Type"] = content_type
    req = urllib.request.Request(url, data=data, method=method, headers=headers)
    with urllib.request.urlopen(req) as resp:
        return json.loads(resp.read().decode("utf-8"))

release = None
try:
    release = api_req(f"https://api.github.com/repos/{owner}/{repo}/releases/tags/{urllib.parse.quote(tag)}")
except urllib.error.HTTPError as e:
    if e.code != 404:
        raise

if release is None:
    payload = json.dumps({
        "tag_name": tag,
        "name": f"Scribe2025UI {tag}",
        "body": notes or f"Release {tag}",
        "draft": draft,
        "prerelease": False,
    }).encode("utf-8")
    release = api_req(f"https://api.github.com/repos/{owner}/{repo}/releases", method="POST", data=payload)

existing_assets = {a["name"]: a["id"] for a in release.get("assets", [])}
upload_base = release["upload_url"].split("{", 1)[0]

for asset_path, ctype in [(zip_path, "application/zip"), (sha_path, "text/plain")]:
    if asset_path.name in existing_assets:
        api_req(
            f"https://api.github.com/repos/{owner}/{repo}/releases/assets/{existing_assets[asset_path.name]}",
            method="DELETE",
            content_type=None,
        )
    upload_url = f"{upload_base}?name={urllib.parse.quote(asset_path.name)}"
    uploaded = api_req(upload_url, method="POST", data=asset_path.read_bytes(), content_type=ctype)
    print(f"Uploaded asset: {uploaded['name']} -> {uploaded['browser_download_url']}")

print(f"Published release: {release['html_url']}")
PY
fi
