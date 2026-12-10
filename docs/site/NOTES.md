# Paddy site notes

These are notes for the person building the site. This file has no front matter, so it is never published.

## Choices and edits

- Pages come from `docs/user` and `docs/dev`. `docs/dev/sensors-research.md` has no front matter on purpose: it is a research note and is never published.
- The sync (`scripts/sync-docs.ts`) copies `docs/img` and `docs/firmware` into `public/` (git-ignored). The Tab5 browser installer is served from `/firmware/`, so keep that path.
- Old addresses keep working: `/docs/<page>.html`, `/dev/<page>.html` and the pages once at the root are small redirect pages the sync writes into `public/`.
- The landing "Latest release" comes from `docs/user/release-notes.md` because Paddy has no `CHANGELOG.md`.
- There is no org standards core in this repo. Point `MAIPAI_STANDARDS_DIR` at a `getmaipai/.github` checkout (the sync runs `std-v0.4.2`'s docs gate from it). Publish with `--require-gate`.
- Build for the project URL: `DOCS_BASE_PATH=/paddy bun run build`. Then copy `out/` to the `gh-pages` branch root (with `.nojekyll`) and push. The Pages source is the `gh-pages` branch.
- Edits to the scaffold, kept on purpose: `src/lib/source.ts` (images are plain URLs, not bundler imports), `src/components/mdx.tsx` (adds the base path to images), `license: 'MIT'` in `src/lib/site.ts`, the About checks, and no `Sponsors` block on the landing page (its link points at the MaiPai account).
