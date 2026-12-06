"use strict";

const { fetchSubscription, loginWithPassword } = require("./src/api");
const { activeSubscriptionWithRemaining, remainingPercent } = require("./src/model");
const { money, percentText, timeText, statusText } = require("./src/format");
const { sanitizeJwt } = require("./src/jwt");
const interval = 5 * 60;

function resetText(iso) {
  const time = Date.parse(iso);
  if (!Number.isFinite(time)) return "Reset date unavailable";
  const day = new Date(time).toLocaleDateString("en-US", { month: "short", day: "numeric" });
  return `Reset on ${day}`;
}

function snapshot(data) {
  const selected = activeSubscriptionWithRemaining(data.subscriptions);
  const balance = money(data.creditBalance, true);
  // A tab separates the two display rows within the helper's headline field.
  const label = selected
    ? `${money(selected.remaining)} / ${money(selected.limit)}\t${resetText(selected.resetAt)}`
    : `余额 ${balance}\tReset date unavailable`;
  const safe = value => value.replace(/[\x00-\x1f\x7f\u2028\u2029]/g, " ");
  const details = data.subscriptions.slice(0, 8).map(sub => {
    const percent = percentText(remainingPercent(sub.remaining, sub.limit));
    return `${safe(sub.name)} · ${safe(statusText(sub.status)) || "有效"} · ${money(sub.remaining)} / ${money(sub.limit)} (${percent}) · ${timeText(sub)}`;
  });
  if (data.subscriptions.length > details.length) details.push(`另有 ${data.subscriptions.length - details.length} 个套餐`);
  const resetSeconds = Math.floor(Date.parse(selected?.resetAt) / 1000) || 0;
  return [`${interval}\t${resetSeconds}\t0`, label, `Krill 余额 ${balance} · ${new Date().toLocaleTimeString("zh-CN")} 更新`, ...details].join("\n");
}

async function run(request, api = { fetchSubscription, loginWithPassword }) {
  if (request.action === "login") return api.loginWithPassword(request.email, request.password);
  const token = sanitizeJwt(request.jwt);
  if (!token || /[^\x21-\x7e]/.test(token) || token.length > 16384) throw new Error("Invalid token");
  if (request.action === "save") return token;
  if (request.action !== "refresh") throw new Error("Unknown action");
  try { return snapshot(await api.fetchSubscription(token)); }
  catch (error) {
    const retrySeconds = Math.ceil((error.retryAfterMs || 0) / 1000);
    const cooldown = retrySeconds || (error.status === 429 ? interval : 0);
    const delay = Math.max(interval, cooldown);
    const text = error.code === "UNAUTHORIZED" ? "请重新登录" : "刷新失败";
    const detail = error.code === "UNAUTHORIZED" ? "请在插件选项中重新登录或更换 JWT。" :
      `请检查网络或稍后重试${error.status ? `（HTTP ${error.status}）` : ""}。`;
    return `${delay}\t0\t${cooldown}\n${text}\n${detail}`;
  }
}

if (require.main === module) (async () => {
  let input = "";
  process.stdin.setEncoding("utf8");
  for await (const chunk of process.stdin) {
    input += chunk;
    if (input.length > 100000) throw new Error("Input too long");
  }
  process.stdout.write(await run(JSON.parse(input)));
})().catch(() => { process.exitCode = 1; });
module.exports = { run, snapshot };
