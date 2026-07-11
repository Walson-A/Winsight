import { defineConfig } from "vite";

export default defineConfig({
  // Chemins relatifs : indispensable pour que le bundle fonctionne servi
  // depuis le ResourceProvider JUCE (racine non déterministe).
  base: "./",
  server: {
    port: 5173,
    strictPort: true,
  },
  build: {
    target: "es2022",
  },
});
