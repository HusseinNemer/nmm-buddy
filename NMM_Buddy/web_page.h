#pragma once
#include <Arduino.h>

const char WEB_PAGE[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>NMM Buddy</title>
<style>
:root { color-scheme: light dark; --bg: #f3f3f3; --card: #fff; --ink: #141414; --soft: #5f5f5f; --line: #dcdcdc; }
@media (prefers-color-scheme: dark) { :root { --bg: #0c0c0c; --card: #161616; --ink: #f5f5f5; --soft: #a3a3a3; --line: #2e2e2e; } }
* { box-sizing: border-box; margin: 0; }
body { background: var(--bg); color: var(--ink); font: 16px/1.5 system-ui, sans-serif; padding: 24px 16px; }
main { max-width: 480px; margin: auto; }
h1 { font-size: 26px; margin-bottom: 16px; }
h2 { font-size: 18px; margin-bottom: 12px; }
section { background: var(--card); border: 1px solid var(--line); border-radius: 12px; padding: 20px; margin-bottom: 16px; }
label { display: block; color: var(--soft); font-size: 14px; margin-bottom: 12px; }
input { display: block; width: 100%; margin-top: 4px; padding: 11px; font: inherit; color: var(--ink); background: var(--bg); border: 1px solid var(--line); border-radius: 8px; }
button { padding: 10px 16px; font: inherit; font-weight: 600; color: var(--card); background: var(--ink); border: 1px solid var(--ink); border-radius: 8px; cursor: pointer; }
button.plain { color: var(--ink); background: none; border-color: var(--line); }
.row { display: flex; gap: 8px; flex-wrap: wrap; }
.item { display: flex; justify-content: space-between; align-items: center; gap: 12px; padding: 12px 0; border-top: 1px solid var(--line); }
.item:first-child { border-top: 0; padding-top: 0; }
.item div:first-child { min-width: 0; overflow-wrap: anywhere; }
.item small, .hint { color: var(--soft); font-size: 14px; }
#message { min-height: 24px; margin-bottom: 12px; font-weight: 600; }
[hidden] { display: none !important; }
</style>
</head>
<body>
<main>
<h1>NMM Buddy</h1>
<p id="message" role="status"></p>

<section id="enter" hidden>
<form id="enterForm">
<h2 id="enterTitle"></h2>
<label>Master password<input id="master" type="password" required maxlength="64"></label>
<label id="repeatLabel">Repeat it<input id="repeat" type="password" maxlength="64"></label>
<p class="hint" id="enterHint"></p><br>
<button id="enterButton"></button>
</form>
</section>

<div id="vault" hidden>
<section><h2>Accounts</h2><div id="list"></div></section>
<section>
<form id="accountForm">
<h2 id="accountTitle">Add an account</h2>
<label>Username<input id="username" required maxlength="64" autocomplete="off"></label>
<label>Email (optional)<input id="email" maxlength="64" autocomplete="off"></label>
<label>Password<input id="password" type="password" maxlength="64" autocomplete="new-password"></label>
<div class="row">
<button>Save</button>
<button type="button" class="plain" id="generate">Make a strong one</button>
<button type="button" class="plain" id="cancel" hidden>Cancel</button>
</div>
</form>
</section>
<section>
<form id="changeForm">
<h2>Change the master password</h2>
<label>Old password<input id="oldPassword" type="password" required maxlength="64"></label>
<label>New password<input id="newPassword" type="password" required minlength="8" maxlength="64"></label>
<button class="plain">Change</button>
</form>
</section>
<div class="row">
<button class="plain" id="clock">Set the clock from this phone</button>
<button class="plain" id="logout">Log out</button>
<button class="plain" id="lock">Lock the device</button>
</div>
</div>
</main>

<script>
const $ = id => document.getElementById(id);
let ready = false;
let editing = -1;

const say = text => { $("message").textContent = text; };

async function call(path, data) {
  const options = data ? { method: "POST", headers: { "Content-Type": "application/json" }, body: JSON.stringify(data) } : {};
  const response = await fetch("/api/" + path, options);
  const result = await response.json();
  if (response.status === 401) showEnter();
  if (!response.ok) throw new Error(result.error);
  return result;
}

async function run(action, done) {
  try {
    say("Please wait...");
    await action();
    say(done || "");
  } catch (error) {
    say(error.message);
  }
}

function showEnter() {
  $("vault").hidden = true;
  $("enter").hidden = false;
  $("enterTitle").textContent = ready ? "Log in" : "Choose a master password";
  $("enterButton").textContent = ready ? "Log in" : "Create";
  $("enterHint").textContent = ready ? "" : "At least 8 characters. If you forget it, the accounts cannot be recovered.";
  $("repeatLabel").hidden = ready;
}

function editAccount(id, account) {
  editing = id;
  $("accountTitle").textContent = id < 0 ? "Add an account" : "Edit " + account.username;
  $("username").value = account.username;
  $("email").value = account.email;
  $("password").value = "";
  $("password").type = "password";
  $("password").placeholder = id < 0 ? "" : "Leave empty to keep the old one";
  $("cancel").hidden = id < 0;
}

const clearForm = () => editAccount(-1, { username: "", email: "" });

function button(text, action) {
  const element = document.createElement("button");
  element.className = "plain";
  element.textContent = text;
  element.onclick = action;
  return element;
}

async function showVault() {
  const accounts = await call("accounts");
  $("enter").hidden = true;
  $("vault").hidden = false;
  $("list").replaceChildren(...accounts.map((account, id) => {
    const item = document.createElement("div");
    const text = document.createElement("div");
    const small = document.createElement("small");
    const buttons = document.createElement("div");
    item.className = "item";
    buttons.className = "row";
    small.textContent = account.email;
    text.append(account.username, document.createElement("br"), small);
    buttons.append(
      button("Edit", () => { editAccount(id, account); $("username").focus(); }),
      button("Delete", () => {
        if (!confirm("Delete " + account.username + "?")) return;
        run(async () => { await call("accounts/delete", { id }); clearForm(); await showVault(); }, "Deleted.");
      }));
    item.append(text, buttons);
    return item;
  }));
  if (!accounts.length) $("list").textContent = "No accounts yet.";
}

function strongPassword() {
  const letters = "abcdefghijkmnpqrstuvwxyzABCDEFGHJKLMNPQRSTUVWXYZ23456789!@#$%&*?";
  let text = "";
  while (text.length < 16) {
    const value = crypto.getRandomValues(new Uint8Array(1))[0];
    if (value < letters.length * 4) text += letters[value % letters.length];
  }
  return text;
}

$("enterForm").onsubmit = event => {
  event.preventDefault();
  const password = $("master").value;
  if (!ready && password !== $("repeat").value) return say("The passwords do not match.");
  run(async () => {
    await call(ready ? "login" : "setup", { password });
    ready = true;
    event.target.reset();
    await showVault();
  });
};

$("accountForm").onsubmit = event => {
  event.preventDefault();
  const data = { id: editing, username: $("username").value, email: $("email").value, password: $("password").value };
  run(async () => { await call("accounts", data); clearForm(); await showVault(); }, "Saved.");
};

$("changeForm").onsubmit = event => {
  event.preventDefault();
  const data = { oldPassword: $("oldPassword").value, newPassword: $("newPassword").value };
  run(async () => { await call("password", data); event.target.reset(); }, "Master password changed.");
};

$("generate").onclick = () => { $("password").type = "text"; $("password").value = strongPassword(); };
$("cancel").onclick = clearForm;
$("logout").onclick = () => run(async () => { await call("logout", {}); clearForm(); showEnter(); });
$("lock").onclick = () => run(async () => { await call("lock", {}); clearForm(); showEnter(); }, "The device is locked.");
$("clock").onclick = () => run(() => {
  const now = new Date();
  return call("time", { year: now.getFullYear(), month: now.getMonth() + 1, day: now.getDate(), hour: now.getHours(), minute: now.getMinutes(), second: now.getSeconds() });
}, "The clock is set.");

run(async () => {
  const state = await call("state");
  ready = state.ready;
  if (state.loggedIn) await showVault(); else showEnter();
});
</script>
</body>
</html>
)rawliteral";
