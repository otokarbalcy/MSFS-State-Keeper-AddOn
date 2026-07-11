const copyStaticFiles = require("esbuild-copy-static-files");
const globalExternals = require("@fal-works/esbuild-plugin-global-externals");
const esbuild = require("esbuild");
const postcss = require("postcss");
const postCssUrl = require("postcss-url");
const postcssPrefixSelector = require("postcss-prefix-selector");
const sassPlugin = require("esbuild-sass-plugin");

const config = {
  entryPoints: ["src/StateKeeperApp.tsx"],
  keepNames: true,
  bundle: true,
  outdir: "dist",
  sourcemap: false,
  minify: false,
  target: "es2017",
  define: { BASE_URL: '"coui://html_ui/efb_ui/efb_apps/MSFSStateKeeper"' },
  plugins: [
    copyStaticFiles({ src: "./src/Assets", dest: "./dist/Assets" }),
    globalExternals.globalExternals({
      "@microsoft/msfs-sdk": { varName: "msfssdk", type: "cjs" },
    }),
    sassPlugin.sassPlugin({
      async transform(source) {
        const { css } = await postcss([
          postCssUrl({ url: "copy" }),
          postcssPrefixSelector({ prefix: ".efb-view.MSFSStateKeeper" }),
        ]).process(source, { from: undefined });
        return css;
      },
    }),
  ],
};

if (process.argv.includes("--watch")) {
  esbuild.context(config).then((context) => context.watch());
} else {
  esbuild.build(config);
}
