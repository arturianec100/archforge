# Memo: Adding a git submodule (doctest, tag, shallow)

Example: `doctest` v2.5.3 in `thirdparty/doctest`, `--depth 1`.

## Get current tag name

```bash
git -C thirdparty/doctest describe --tags --exact-match
```

## Adding

```bash
# 1. Add the submodule (shallow)
git submodule add --depth 1 https://github.com/doctest/doctest.git thirdparty/doctest

# 2. Switch to the desired tag (shallow-fetch only that tag)
cd thirdparty/doctest
git fetch --depth 1 origin tag v2.5.3
git checkout v2.5.3
cd ../..

# 3. Commit (records the specific commit the tag points to)
git add .gitmodules thirdparty/doctest
git commit -m "Add doctest v2.5.3 as submodule"
```

Verification:

```bash
git submodule status                        # should show the commit that v2.5.3 points to
git -C thirdparty/doctest describe --tags   # -> v2.5.3
```

## Notes

- `git submodule add -b <ref>` is designed for branches and is unreliable for tags, which is why the tag is set via `fetch` + `checkout`.
- After checking out a tag, the submodule is in a detached HEAD state. This is normal: the superproject only records the commit SHA.
- The submodule is already `--depth 1`, so `git fetch --depth 1 origin tag ...` does not pull the full history.
- If the tag can't be found, check that it exists: `git ls-remote --tags https://github.com/doctest/doctest.git`.

## Optional: make the submodule shallow for everyone who clones

```bash
git config -f .gitmodules submodule.thirdparty/doctest.shallow true
git add .gitmodules
```

## Cloning a project that has this submodule

```bash
git clone --recurse-submodules --shallow-submodules <project-url>

# or, if already cloned:
git submodule update --init --depth 1 thirdparty/doctest
```

## Updating to a different tag

```bash
cd thirdparty/doctest
git fetch --depth 1 origin tag vX.Y.Z
git checkout vX.Y.Z
cd ../..
git add thirdparty/doctest
git commit -m "Bump doctest to vX.Y.Z"
```

## Removing the submodule

```bash
git submodule deinit -f thirdparty/doctest
git rm -f thirdparty/doctest
rm -rf .git/modules/thirdparty/doctest
git commit -m "Remove doctest submodule"
```
