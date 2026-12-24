// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vixen420
//
// Checks on the ExtendScript files that need no Illustrator:
//
//   node --test tests/scripts.test.cjs
//
// The scripts run here against a stand-in for the Illustrator DOM, so a pass
// says nothing about how Illustrator itself behaves.

const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const scripts = path.join(__dirname, '..', 'scripts');

/* A script with its #include lines replaced by the files they name, which is
   what ExtendScript does with them. */
function source(name) {
    const file = path.join(scripts, name);
    return fs.readFileSync(file, 'utf8').replace(/^#include "([^"]+)"/gm,
        (line, included) => source(path.join(path.dirname(name), included)));
}

function run(name, selection) {
    const commands = [];
    const alerts = [];
    const app = {
        documents: { length: 1 },
        activeDocument: {},
        selection,
        executeMenuCommand: command => commands.push(command),
        preferences: { getStringPreference: () => '', setStringPreference: () => {} }
    };
    const context = vm.createContext({ app, alert: message => alerts.push(message) });
    vm.runInContext(source(name), context, { filename: name });
    return { context, commands, alerts };
}

/* Selected characters: one object rather than an array, whose length is the
   number of characters and which has nothing at [0]. */
const characters = { typename: 'TextRange', length: 4 };

test('selected characters are not a selection of objects', () => {
    assert.equal(run('lib/SubgroupCore.jsxinc', characters).context.sgSelectionArray().length, 0);
});

test('an insertion point and an empty selection give no objects', () => {
    for (const selection of [{ typename: 'TextRange', length: 0 }, [], null]) {
        assert.equal(run('lib/SubgroupCore.jsxinc', selection).context.sgSelectionArray().length, 0);
    }
});

test('selected objects come back as they are', () => {
    const item = { typename: 'PathItem' };
    const found = run('lib/SubgroupCore.jsxinc', [item]).context.sgSelectionArray();
    assert.equal(found.length, 1);
    assert.equal(found[0], item);
});

test('Group leaves selected characters to the native command, without an error', () => {
    const { commands, alerts } = run('Group.jsx', characters);
    assert.deepEqual(commands, ['group']);
    assert.deepEqual(alerts, []);
});

test('Align To Anchor asks for objects when characters are selected', () => {
    const { alerts } = run('Align To Anchor.jsx', characters);
    assert.equal(alerts.length, 1);
    assert.match(alerts[0], /Select a group, or two or more objects\./);
});

/* ExtendScript reads a file without a BOM in the system code page, so a literal
   glyph in one shows as something else on another machine. */
test('the scripts are plain ASCII', () => {
    const files = fs.readdirSync(scripts, { recursive: true }).filter(name => /\.jsx(inc)?$/.test(name));
    assert.equal(files.length, 5);
    for (const name of files) {
        const lines = fs.readFileSync(path.join(scripts, name), 'utf8').split('\n');
        lines.forEach((line, i) => assert.doesNotMatch(line, /[^\x00-\x7f]/, `${name}:${i + 1}`));
    }
});
