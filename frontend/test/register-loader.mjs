import { existsSync } from "node:fs";
import { registerHooks } from "node:module";
import { dirname, extname, resolve as resolvePath } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";

/** Resolves tsconfig aliases and extensionless imports for Node's built-in TypeScript stripping. */
registerHooks({
  resolve(specifier, context, nextResolve) {
    const candidates = [];

    if (specifier.startsWith("@/")) {
      const raw = resolvePath(process.cwd(), specifier.slice(2));
      candidates.push(raw.endsWith(".ts") ? raw : `${raw}.ts`);
    } else if (specifier.startsWith(".") && !extname(specifier)) {
      const parent = context.parentURL ? fileURLToPath(context.parentURL) : process.cwd();
      const raw = resolvePath(dirname(parent), specifier);
      candidates.push(`${raw}.ts`, resolvePath(raw, "index.ts"));
    }

    for (const candidate of candidates) {
      if (existsSync(candidate)) {
        return { url: pathToFileURL(candidate).href, shortCircuit: true };
      }
    }
    return nextResolve(specifier, context);
  },
});
