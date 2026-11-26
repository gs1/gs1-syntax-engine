/**
 *  Emscripten --pre-js for the JS-only build, which instantiates the wasm2js
 *  translation of the module in place of loading a .wasm file.
 *
 *  gs1encoderWasm2js and gs1encoderWasm2jsI64Imports are defined ahead of the
 *  glue by wasm2js-assemble.mjs.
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

Module["instantiateWasm"] = (imports, receiveInstance) => {
  // wasm2js passes each 64-bit import argument as a (low, high) pair, whereas the glue expects a BigInt
  for (const [mod, name, params] of gs1encoderWasm2jsI64Imports) {
    const f = imports[mod][name];
    imports[mod][name] = (...args) => {
      const out = [];
      for (let p = 0, a = 0; p < params.length; p++)
        out.push(
          params[p] === "i64"
            ? BigInt(args[a++] >>> 0) | (BigInt(args[a++] | 0) << 32n)
            : args[a++],
        );
      return f(...out);
    };
  }

  // Older Emscripten takes the exports from the return value rather than from the callback
  const exports = gs1encoderWasm2js(imports);
  receiveInstance({ exports });
  return exports;
};
