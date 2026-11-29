import assert from "node:assert/strict";
import { readdirSync, readFileSync, statSync } from "node:fs";
import { join } from "node:path";
import test from "node:test";

function sourceFiles(dir: string): string[] {
  const files: string[] = [];
  for (const entry of readdirSync(dir)) {
    const full = join(dir, entry);
    if (statSync(full).isDirectory()) {
      files.push(...sourceFiles(full));
    } else if (/\.tsx?$/.test(entry)) {
      files.push(full);
    }
  }
  return files;
}

const domain = sourceFiles(join(process.cwd(), "lib/domain"));
const presentation = sourceFiles(join(process.cwd(), "lib/presentation"));

test("domain imports no framework or outer layer", () => {
  assert.ok(domain.length > 0);

  const forbidden = [
    /from ["'](?:next|react|formik|@ovenbird\/react|@tanstack\/react-query)["']/,
    /from ["']@\/lib\/(?:infrastructure|presentation)\//,
  ];

  for (const file of domain) {
    const source = readFileSync(file, "utf8");
    for (const pattern of forbidden) {
      assert.equal(pattern.test(source), false, `${file} crosses the domain boundary`);
    }
  }
});

test("presentation does not reach into infrastructure", () => {
  assert.ok(presentation.length > 0);

  for (const file of presentation) {
    const source = readFileSync(file, "utf8");
    assert.equal(
      /from ["']@\/lib\/infrastructure\//.test(source),
      false,
      `${file} crosses the presentation boundary`,
    );
  }
});
