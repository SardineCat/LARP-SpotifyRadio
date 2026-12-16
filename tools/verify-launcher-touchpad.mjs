// SPDX-License-Identifier: GPL-3.0-or-later
import assert from 'node:assert/strict';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { configureLauncher, launcherPaths, planLauncherTouchpad } from './launcher-touchpad.mjs';
import { SetupTransaction } from './setup-transaction.mjs';

const assignment = "$env:LARP_DS_TOUCHPAD = 'map'";
for (const nl of ['\n','\r\n']) {
    const header = '# launcher café'+nl+'param([string]$Path)'+nl;
    const source = header+'Start-Process -FilePath $Path'+nl;
    const expected = header+assignment+nl+'Start-Process -FilePath $Path'+nl;
    for (const encode of [
        s=>Buffer.from(s),
        s=>Buffer.concat([Buffer.from([239,187,191]),Buffer.from(s)]),
        s=>Buffer.concat([Buffer.from([255,254]),Buffer.from(s,'utf16le')]),
        s=>Buffer.concat([Buffer.from([254,255]),Buffer.from(s,'utf16le').swap16()])
    ]) {
        const changed=configureLauncher(encode(source));
        assert.deepEqual(changed,encode(expected));
        assert.deepEqual(configureLauncher(changed),changed);
    }
    const comment="# $env:LARP_DS_TOUCHPAD = 'off'"+nl;
    assert.equal(configureLauncher(Buffer.from(comment+'Start-Process game.exe'+nl)).toString(),
        comment+assignment+nl+'Start-Process game.exe'+nl);
    const old="$env:LARP_DS_TOUCHPAD = 'off' # keep comment"+nl+'Start-Process game.exe'+nl;
    assert.equal(configureLauncher(Buffer.from(old)).toString(),assignment+' # keep comment'+nl+'Start-Process game.exe'+nl);
}
for (const invalid of [
    "if ($true) { $env:LARP_DS_TOUCHPAD = 'off' }\nStart-Process game.exe\n",
    "$env:LARP_DS_TOUCHPAD = 'off'\n$env:LARP_DS_TOUCHPAD = 'map'\n",
    "$env:LARP_DS_TOUCHPAD = $mode\nStart-Process game.exe\n",
    "Set-Item Env:LARP_DS_TOUCHPAD map\nStart-Process game.exe\n",
    "Start-Process game.exe\n# SIG # Begin signature block\n",
    "param(\n"
]) assert.throws(()=>configureLauncher(Buffer.from(invalid)));

const root=fs.realpathSync(fs.mkdtempSync(path.join(os.tmpdir(),'sr-touch-')));
const {file,backup}=launcherPaths(root);
const user=launcherPaths(root,true);
const policy={managed:[file,backup,user.file,user.backup],inis:[],originals:[]};
const source=Buffer.from("# original\r\nStart-Process game.exe\r\n");
const desired=Buffer.from("# original\r\n"+assignment+"\r\nStart-Process game.exe\r\n");
async function apply(action,receipt,interrupt=false) {
    const transaction=new SetupTransaction(root,null), preparations=[];
    const plan=planLauncherTouchpad(action,root,receipt,transaction,preparations);
    if(interrupt) {
        const finish=transaction.finish;
        transaction.finish=async()=>{throw new Error('interrupted before commit moves');};
        await assert.rejects(transaction.execute(async()=>{for(const prepare of preparations)await prepare();},plan.verify),/interrupted/);
        transaction.finish=finish;
        assert.equal(await SetupTransaction.recover(root,null,policy),true);
    } else {
        await transaction.execute(async()=>{for(const prepare of preparations)await prepare();},plan.verify);
    }
    return plan;
}
try {
    fs.mkdirSync(path.dirname(file));
    const missing=await apply('install');
    assert.match(missing.message,/not found/);
    fs.writeFileSync(file,source);
    const installed=await apply('install',undefined,true);
    assert.deepEqual(fs.readFileSync(file),desired);
    assert.deepEqual(fs.readFileSync(backup),source);
    const updated=await apply('update',installed.receipt);
    assert.deepEqual(updated.receipt,installed.receipt);
    assert.deepEqual(fs.readFileSync(file),desired);
    await apply('uninstall',updated.receipt,true);
    assert.deepEqual(fs.readFileSync(file),source);
    assert.equal(fs.existsSync(backup),false);

    fs.writeFileSync(file,desired);
    assert.equal((await apply('install')).receipt,undefined);
    assert.equal(fs.existsSync(backup),false);
    fs.writeFileSync(file,source);
    const second=await apply('install');
    const userEdit=Buffer.concat([desired,Buffer.from('# user edit\r\n')]);
    fs.writeFileSync(file,userEdit);
    assert.match((await apply('update',second.receipt)).message,/preserved/);
    assert.match((await apply('uninstall',second.receipt)).message,/preserved/);
    assert.deepEqual(fs.readFileSync(file),userEdit);
    assert.deepEqual(fs.readFileSync(backup),source);
    assert.match((await apply('install')).message,/unregistered backup/);
    assert.deepEqual(fs.readFileSync(file),userEdit);

    // A modern runner keeps its own launcher unchanged. Prior edited legacy
    // backups are retained; the user override is independently owned.
    const modern=Buffer.from("$userScript = Join-Path $root 'user.ps1'\r\nif (Test-Path $userScript) { . $userScript }\r\nStart-Process game.exe\r\n");
    fs.writeFileSync(file,modern);
    const migrated=await apply('update',second.receipt,true);
    assert.equal(migrated.receipt.version,2);
    assert.deepEqual(migrated.receipt.legacy,second.receipt);
    assert.match(fs.readFileSync(user.file,'utf8'),/LARP_DS_TOUCHPAD = 'map'/);
    assert.deepEqual(fs.readFileSync(file),modern);
    assert.equal((await apply('update',migrated.receipt)).receipt.user.patched,migrated.receipt.user.patched);
    await apply('uninstall',migrated.receipt,true);
    assert(!fs.existsSync(user.file));
    assert.deepEqual(fs.readFileSync(file),modern);
    assert.deepEqual(fs.readFileSync(backup),source);
    const originalUser=Buffer.from("# personal settings\r\n$env:LARP_FRAME_RATE = '60'\r\n");
    fs.writeFileSync(user.file,originalUser);
    const installedUser=await apply('install');
    assert.deepEqual(fs.readFileSync(user.backup),originalUser);
    assert.match(fs.readFileSync(user.file,'utf8'),/LARP_DS_TOUCHPAD = 'map'/);
    await apply('uninstall',installedUser.receipt);
    assert.deepEqual(fs.readFileSync(user.file),originalUser);
    assert(!fs.existsSync(user.backup));
} finally {fs.rmSync(root,{recursive:true,force:true});}
console.log('Launcher syntax, encoding, install/update/uninstall, recovery and preservation checks passed.');
