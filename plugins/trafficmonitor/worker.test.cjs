"use strict";
const test = require("node:test");
const assert = require("node:assert/strict");
// Exercise the assembled client so missing shared modules also fail this test.
const { run } = require("./build/plugins/KrillUsage/worker.cjs");
const refresh = (data) => run({ action: "refresh", jwt: "synthetic" }, { fetchSubscription: async () => data });
const sub = (status, remaining, name) => ({ status, remaining, limit: 100, name, type: "daily" });

test("first spendable active plan follows server order and tooltip shows balance", async () => {
  const subscriptions = [sub("expired", 88, "old"), sub("active", 0, "empty"), sub("active", 12, "first"), sub("active", 99, "last")];
  const [delay, value, tip, ...plans] = (await refresh({ creditBalance: 3, subscriptions })).split("\n");
  assert.equal(delay, "300\t0\t0"); assert.equal(value, "$12 / $100\tReset date unavailable"); assert.match(tip, /\$3\.00/); assert.equal(plans.length, 4);
});
test("second row uses the selected plan local reset date in English without a clock time", async () => {
  const localReset = new Date(2026, 11, 7, 0, 5);
  const plan = { ...sub("active", 23, "first"), limit: 60, resetAt: localReset.toISOString(), endAt: "2028-01-01T00:00:00Z" };
  const other = { ...plan, resetAt: "2029-01-01T00:00:00Z" };
  const label = async () => (await refresh({ subscriptions: [plan, other] })).split("\n")[1];
  assert.equal(await label(), "$23 / $60\tReset on Dec 7");
  assert.equal((await refresh({ subscriptions: [plan] })).split("\n")[0], `300\t${localReset.getTime() / 1000}\t0`);
  plan.resetAt = "invalid";
  assert.equal(await label(), "$23 / $60\tReset date unavailable");
});
test("empty or depleted packages show the account balance", async () => {
  for (const subscriptions of [[], [sub("active", 0, "empty")]]) {
    assert.equal((await refresh({ creditBalance: 12.5, subscriptions })).split("\n")[1], "余额 $12.50\tReset date unavailable");
  }
});
test("authentication, network errors, and retry-after return displayable states", async () => {
  for (const [error, expected] of [[{ code: "UNAUTHORIZED" }, /300\t0\t0\n请重新登录/], [{ code: "NETWORK" }, /300\t0\t0\n刷新失败/], [{ status: 429 }, /300\t0\t300\n刷新失败/], [{ status: 503, retryAfterMs: 12000 }, /300\t0\t12\n刷新失败/], [{ status: 429, retryAfterMs: 450000 }, /450\t0\t450\n刷新失败/]]) {
    const result = await run({ action: "refresh", jwt: "synthetic" }, { fetchSubscription: async () => { throw error; } });
    assert.match(result, expected);
  }
});
test("manual token and password login use independent credential flows", async () => {
  assert.equal(await run({ action: "save", jwt: "Bearer synthetic" }), "synthetic");
  await assert.rejects(run({ action: "save", jwt: "bad\nvalue" }));
  const token = await run({ action: "login", email: "user@example.invalid", password: "test" }, {
    loginWithPassword: async (email, password) => { assert.equal(email, "user@example.invalid"); assert.equal(password, "test"); return "synthetic"; }
  });
  assert.equal(token, "synthetic");
});
