/**
 *  Assemble the JS-only build of the GS1 Barcode Syntax Engine.
 *
 *  Usage: node wasm2js-assemble.mjs <module.wat> <wasm2js.js> <glue.mjs> <js_optimizer.py> <output.mjs>
 *
 *  The glue is Emscripten's output for a normal wasm build linked with
 *  wasm2js-pre.js. It is preceded by binaryen's wasm2js translation of that
 *  .wasm, minified as emcc minifies it, and by the list of imports that take
 *  64-bit arguments, which the pre-js hook adapts.
 *
 *  Copyright (c) 2026 GS1 AISBL.
 *
 *  Licensed under the Apache License, Version 2.0 (the "License");
 *  you may not use this file except in compliance with the License.
 *
 *  You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 *  Unless required by applicable law or agreed to in writing, software
 *  distributed under the License is distributed on an "AS IS" BASIS,
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *  See the License for the specific language governing permissions and
 *  limitations under the License.
 *
 */

import { execFileSync } from "node:child_process";
import { readFileSync, rmSync, writeFileSync } from "node:fs";

const [watFile, wasm2jsFile, glueFile, jsOptimizer, outFile] =
  process.argv.slice(2);
if (!outFile) {
  console.error(
    "Usage: node wasm2js-assemble.mjs <module.wat> <wasm2js.js> <glue.mjs> <js_optimizer.py> <output.mjs>",
  );
  process.exit(1);
}

function fail(msg) {
  console.error(`wasm2js-assemble: ${msg}`);
  process.exit(1);
}

// Value types of the (param ...) or (result ...) groups in a line of wasm-dis output
function types(line, kind) {
  return [...line.matchAll(new RegExp(`\\(${kind} ([^()]*)\\)`, "g"))].flatMap(
    (m) => m[1].split(" ").filter((t) => t && !t.startsWith("$")),
  );
}

const wat = readFileSync(watFile, "utf8").split("\n");

// Only 64-bit import arguments can be adapted, so refuse any other 64-bit value at the boundary
const i64Imports = [];
const funcs = new Map();
const globals = new Map();
for (const line of wat) {
  let m;
  if ((m = /^ \(import "([^"]+)" "([^"]+)" \(func /.exec(line))) {
    const params = types(line, "param");
    if (types(line, "result").includes("i64"))
      fail(`import ${m[1]}.${m[2]} returns a 64-bit value`);
    if (params.includes("i64")) i64Imports.push([m[1], m[2], params]);
  } else if ((m = /^ \(func (\S+)/.exec(line))) {
    funcs.set(m[1], line);
  } else if ((m = /^ \(global (\S+) (?:\(mut )?(\w+)/.exec(line))) {
    globals.set(m[1], m[2]);
  }
}
for (const line of wat) {
  const m = /^ \(export "([^"]+)" \((func|global) (\S+)\)\)/.exec(line);
  if (!m) continue;
  const i64 =
    m[2] === "func"
      ? [
          ...types(funcs.get(m[3]) ?? "", "param"),
          ...types(funcs.get(m[3]) ?? "", "result"),
        ].includes("i64")
      : globals.get(m[3]) === "i64";
  if (i64) fail(`export ${m[1]} has a 64-bit type`);
}

// Minify as emcc did for its own wasm2js output, including its fix-ups for the js optimizer
const tmp = `${outFile}.wasm2js.tmp.js`;
const js = readFileSync(wasm2jsFile, "utf8")
  .replaceAll("\n function $", "\nfunction $")
  .replaceAll("\n }", "\n}");
writeFileSync(tmp, `// EMSCRIPTEN_START_ASM\n${js}// EMSCRIPTEN_END_ASM\n`);
execFileSync(
  process.env.EMSDK_PYTHON || "python3",
  [jsOptimizer, tmp, "minifyNames", "--minify-whitespace"],
  { stdio: "inherit" },
);
const minified = readFileSync(`${tmp}.jsopt.js`, "utf8").replace(
  /^\/\/ EMSCRIPTEN_(START|END)_ASM\n/gm,
  "",
);
rmSync(tmp);
rmSync(`${tmp}.jsopt.js`);
if (!/^function instantiate\(/.test(minified))
  fail("unexpected wasm2js output");

writeFileSync(
  outFile,
  [
    "// JS-only build: the library compiled to wasm, then translated to JavaScript by binaryen's wasm2js",
    "// WebAssembly is absent where wasm is disabled (e.g. Apple Lockdown Mode); the glue then needs only its RuntimeError",
    "const WebAssembly = globalThis.WebAssembly ?? { RuntimeError: Error };",
    `const gs1encoderWasm2jsI64Imports = ${JSON.stringify(i64Imports)};`,
    `const gs1encoderWasm2js = (() => {\n${minified.trimEnd()}\nreturn instantiate;\n})();`,
    readFileSync(glueFile, "utf8"),
  ].join("\n"),
);
