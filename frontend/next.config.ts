import type { NextConfig } from "next";

const nextConfig: NextConfig = {
  /* config options here */
  // Test harness builds into a separate directory so it never disturbs a running dev server.
  distDir: process.env.NEXT_DIST_DIR ?? ".next",
  // Ovenbird Cloud docs require transpiling the React SDK in Next.js.
  transpilePackages: ["@ovenbird/react"],
  experimental: {
    agentFeedback: true,
  },
  cacheComponents: true,
  partialPrefetching: true,
  turbopack: {
    rules: {
      "*.css": {
        loaders: ["@tailwindcss/turbopack"],
        as: "*.css",
      },
    },
  },
};

export default nextConfig;
