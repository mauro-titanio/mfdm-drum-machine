import { defineConfig } from 'astro/config';

// Compatible out of the box with Vercel and GitHub Pages (static output).
// For GitHub Pages under a repo subpath, set SITE_URL and BASE_PATH via env vars.
export default defineConfig({
  output: 'static',
  site: process.env.SITE_URL || 'https://mauro-titanio.github.io',
  base: process.env.BASE_PATH || '/',
  build: {
    assets: '_assets',
  },
});
