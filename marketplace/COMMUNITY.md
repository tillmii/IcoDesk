# Community marketplace (0.9.0)

The browser loads [community.json](community.json) alongside the original
interval catalog. Each has a separate validated offline cache. Existing
firmware can still use catalog.json. Installed layouts and values are stored
on the device and continue to work without GitHub.

## Publishing

1. Open a copy in the editor, adjust the layout and test it. Choose
   **Veröffentlichen**. Use your GitHub login and a stable lowercase slug.
2. Set a three-part release version, description, changes, license, preview
   color and up to six comma-separated tags. Check all default values for
   personal data and make sure you may distribute the content.
3. Download the JSON package to share privately. To submit publicly, copy
   the complete package text into the JSON block of the prefilled GitHub
   issue and submit it. The editor does not submit or sign in for you.

Each catalog entry is a single portable object with a manifest and layout.
See the first entry in community.json for an example. The identity combines
the author and slug. The semantic release is independent of the integer
layout version. Only layout-v1 is accepted. Limits are 8 KiB per compact
layout, 2 KiB per compact manifest, 128 entries and 256 KiB for the catalog.
Use the same identity and a higher release for updates. Preserve setting
keys and types. The UI previews removed and incompatible values before
applying changes to an individual copy. Editor copies lose their update
association. Legacy interval updates still replace phases on confirmation.

## Review

A maintainer can create and apply the label `marketplace-review` to an
issue. The workflow reads the issue event, compares the author to the
submitter, validates the JSON and tests a new catalog on a review branch.
Only add the label after checking the submission. GitHub Actions needs
permission to push a branch and create pull requests. If PR creation is
disabled, open a PR manually from the generated branch. Review attribution,
license, memory limits, visual output and changes before merging.
The workflow never merges automatically.

For local review, set GITHUB_EVENT_PATH to a saved GitHub issues event and
run `node scripts/community.mjs --issue` in a clean checkout. This modifies
marketplace/community.json. Run `node --test frontend/test/*.test.js` and
the host config test before merging. The new catalog becomes available
after GitHub's raw content cache refreshes.
