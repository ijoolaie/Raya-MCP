import assert from "node:assert/strict";
import { decodeBrokerUtf8 } from "./broker-client.mjs";

assert.equal(decodeBrokerUtf8(Buffer.from("ASCII text", "utf8")), "ASCII text");
assert.equal(decodeBrokerUtf8(Buffer.from("سلام 😀", "utf8")), "سلام 😀");
assert.equal(decodeBrokerUtf8(Buffer.from([0x61, 0x00, 0x62])), "a\u0000b", "NUL is valid UTF-8 and must be preserved");

for (const invalid of [
  Buffer.from([0xc0, 0xaf]),       // overlong sequence
  Buffer.from([0x80]),             // isolated continuation
  Buffer.from([0xe2, 0x82]),        // truncated three-byte sequence
  Buffer.from([0xed, 0xa0, 0x80])   // UTF-16 surrogate code point
]) {
  assert.throws(
    () => decodeBrokerUtf8(invalid),
    /not valid UTF-8/,
    "invalid UTF-8 must fail closed instead of being replaced"
  );
}

console.log("BROKER_UTF8_CONTRACT_ACCEPTANCE_PASS");
