# GitHub Pages Ephemeral Wasm Preview Cheat Sheet

A quick workflow for testing CMake + Emscripten builds on GitHub Pages without polluting your `main` branch commit history with binary artifacts.

---

## 1. One-Time Setup

### GitHub Repository Settings

1. Go to **Settings → Pages → Build and deployment**.
2. Set **Source** to **Deploy from a branch**.
3. Select the `gh-pages` branch and `/ (root)` folder, then click **Save** (you can do this right after pushing the branch below).

### Local Git & Worktree Setup

Ignore the local preview directory in `main` so Git never tracks it there:

```bash
echo "gh-pages-preview/" >> .gitignore
git add .gitignore
git commit -m "chore: ignore gh-pages-preview directory"
```

Create an orphan `gh-pages` branch (with no shared history with `main`) and mount it as a worktree in `./gh-pages-preview`:

```bash
# Create and push an empty orphan branch
git checkout --orphan gh-pages
git reset --hard
git commit --allow-empty -m "init gh-pages preview branch"
git push -u origin gh-pages

# Switch back to main and attach the worktree locally
git checkout main
git worktree add gh-pages-preview gh-pages
```

---

## 2. Build → Deploy → Iterate Loop

Build your project using your CMake preset, copy the output (`index.html`, `.js`, `.wasm`, `.data`) into `gh-pages-preview/`, and force-push to keep only the latest snapshot:

```bash
# 1. Build with CMake Presets
cmake --preset wasm-test
cmake --build --preset wasm-test

# 2. Sync artifacts to the worktree (adjust source path as needed)
rm -rf gh-pages-preview/*
cp -r build/wasm-test/dist/* gh-pages-preview/
touch gh-pages-preview/.nojekyll

# 3. Amend/overwrite and force-push to GitHub Pages
git -C gh-pages-preview add -A
git -C gh-pages-preview commit --amend -m "temp wasm build" --allow-empty
git -C gh-pages-preview push --force
```

Your build will be live at `https://<username>.github.io/<repo>/` within \~10–60 seconds.

---

## 3. Cleanup After Testing

Once you are done testing, remove the local worktree and delete the `gh-pages` branch locally and remotely. Your `main` branch remains completely clean.

```bash
# Remove the local worktree directory
git worktree remove --force gh-pages-preview

# Delete the branch locally and on GitHub
git branch -D gh-pages
git push origin --delete gh-pages
```

### Emergency Cleanup (If Binaries Accidentally Landed in `main`)

* **Before pushing:**

  ```bash
  git reset --soft HEAD~1
  git reset HEAD -- path/to/artifacts
  ```
* **After pushing:** Use `git-filter-repo` to purge the path from history, then force-push:

  ```bash
  git filter-repo --path path/to/artifacts --invert-paths --force
  git push --force
  ```

---

## Notes for Emscripten on GitHub Pages

* **Relative Paths:** Ensure your HTML/JS loader loads `.wasm` and `.data` using relative paths, since Project Pages are hosted under `/<repo>/` rather than `/`.
* **No `SharedArrayBuffer` / `pthreads`:** GitHub Pages does not allow setting custom `Cross-Origin-Opener-Policy` (COOP) or `Cross-Origin-Embedder-Policy` (COEP) headers. Builds requiring `SharedArrayBuffer` will fail to initialize unless compiled without `-pthread`.