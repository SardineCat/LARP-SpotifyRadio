// SPDX-License-Identifier: GPL-3.0-or-later
// Port of SardineCat alpha.34 launcher configuration to the unified transaction engine.
// Parse the launcher as data only: never execute its contents.
import fs from 'node:fs';
import path from 'node:path';
import { createHash } from 'node:crypto';
import { spawnSync } from 'node:child_process';
import { assertUnredirectedPaths } from './setup-transaction.mjs';

const maxBytes = 1024 * 1024;
const sha = bytes => createHash('sha256').update(bytes).digest('hex');
const hexHash = value => typeof value === 'string' && /^[0-9a-f]{64}$/.test(value);
export function launcherPaths(root) {
    const file = path.join(root, 'bin', 'launch.ps1');
    return {file, backup: file + '.spotify-radio-touchpad-original'};
}

const analyzer = String.raw`
$ErrorActionPreference = 'Stop'
function Parse-Launcher([string]$s) {
    $t = $null; $e = $null
    $a = [System.Management.Automation.Language.Parser]::ParseInput($s,[ref]$t,[ref]$e)
    if ($e.Count -ne 0) { throw 'Launcher syntax is not recognized.' }
    return @{ Ast=$a; Tokens=$t }
}
try {
    $s = [Text.Encoding]::Unicode.GetString([Convert]::FromBase64String([Console]::ReadLine()))
    if ($s -match '(?im)^\s*# SIG # Begin signature block') { throw 'Signed launcher left unchanged.' }
    $p = Parse-Launcher $s; $a = $p.Ast
    if ($null -eq $a.EndBlock -or -not $a.EndBlock.Unnamed -or $null -ne $a.BeginBlock -or $null -ne $a.ProcessBlock -or $null -ne $a.DynamicParamBlock -or $a.EndBlock.Statements.Count -eq 0) {
        throw 'Unsupported launcher structure.'
    }
    $refs = @($a.FindAll({param($n) $n -is [System.Management.Automation.Language.VariableExpressionAst] -and $n.VariablePath.UserPath -ieq 'env:LARP_DS_TOUCHPAD'},$true))
    $mentions = @($p.Tokens | Where-Object { $_.Kind -ne 'Comment' -and $_.Text -match 'LARP_DS_TOUCHPAD' })
    if ($refs.Count -eq 0 -and $mentions.Count -eq 0) {
        $i = $a.EndBlock.Statements[0].Extent.StartOffset
        $nl = if ($s.Contains(([string][char]13)+[char]10)) { ([string][char]13)+[char]10 } else { [string][char]10 }
        $s = $s.Insert($i, '$env:LARP_DS_TOUCHPAD = ''map'''+$nl)
    } elseif ($refs.Count -eq 1 -and $mentions.Count -eq 1) {
        $assign = $refs[0].Parent
        if ($assign -isnot [System.Management.Automation.Language.AssignmentStatementAst] -or $assign.Left -ne $refs[0] -or $assign.Operator -ne 'Equals' -or $a.EndBlock.Statements -notcontains $assign) { throw 'Existing touchpad setting is not a simple top-level assignment.' }
        $rhs = $assign.Right.Extent.Text
        if ($rhs -notmatch '^(?:''[A-Za-z0-9_-]+''|"[A-Za-z0-9_-]+")$') { throw 'Existing touchpad value is dynamic or unfamiliar.' }
        if ($rhs.Substring(1,$rhs.Length-2) -ceq 'map') { [Console]::WriteLine('UNCHANGED'); exit 0 }
        $i = $assign.Right.Extent.StartOffset
        $s = $s.Remove($i,$assign.Right.Extent.EndOffset-$i).Insert($i, '''map''')
    } else { throw 'Multiple or indirect touchpad references; manual review required.' }
    $null = Parse-Launcher $s
    [Console]::WriteLine('PATCH:'+ [Convert]::ToBase64String([Text.Encoding]::Unicode.GetBytes($s)))
} catch { [Console]::WriteLine('SKIP:'+ $_.Exception.Message); exit 0 }
`;

function parseLauncher(text) {
    if (process.platform !== 'win32' || !process.env.SystemRoot)
        throw new Error('Windows PowerShell parser unavailable.');
    const executable = path.join(process.env.SystemRoot, 'System32', 'WindowsPowerShell', 'v1.0', 'powershell.exe');
    const result = spawnSync(executable, ['-NoLogo','-NoProfile','-NonInteractive','-EncodedCommand',
        Buffer.from(analyzer,'utf16le').toString('base64')], {
        input: Buffer.from(text,'utf16le').toString('base64')+'\n',
        encoding:'utf8', windowsHide:true, timeout:15000, maxBuffer:8*maxBytes
    });
    if (result.error || result.status !== 0) throw new Error('Launcher syntax check failed.');
    const answer = result.stdout.trim();
    if (answer === 'UNCHANGED') return text;
    if (answer.startsWith('SKIP:')) throw new Error(answer.slice(5).split(/\r?\n/)[0]);
    if (!/^PATCH:[A-Za-z0-9+/]+={0,2}$/.test(answer)) throw new Error('Unexpected launcher parser output.');
    const decoded = Buffer.from(answer.slice(6),'base64');
    if (decoded.length % 2) throw new Error('Invalid launcher parser output.');
    return decoded.toString('utf16le');
}

// Strict round-trip encoding check. Unknown encodings are preserved, not guessed.
export function configureLauncher(input, parse = parseLauncher) {
    if (!input.length || input.length > maxBytes) throw new Error('Launcher is empty or unusually large.');
    if (input.subarray(0,4).equals(Buffer.from([255,254,0,0])) ||
        input.subarray(0,4).equals(Buffer.from([0,0,254,255]))) throw new Error('Unsupported launcher encoding.');
    let encoding='utf8', bom=0, bigEndian=false;
    if (input.subarray(0,3).equals(Buffer.from([239,187,191]))) bom=3;
    else if (input.subarray(0,2).equals(Buffer.from([255,254]))) {bom=2;encoding='utf16le';}
    else if (input.subarray(0,2).equals(Buffer.from([254,255]))) {bom=2;encoding='utf16le';bigEndian=true;}
    const raw=input.subarray(bom);
    if (encoding==='utf16le' && raw.length%2) throw new Error('Unsupported launcher encoding.');
    const text=(bigEndian?Buffer.from(raw).swap16():raw).toString(encoding);
    const encode=value=>{
        const body=Buffer.from(value,encoding);
        return bigEndian?body.swap16():body;
    };
    if (text.includes('\0') || !encode(text).equals(raw)) throw new Error('Unsupported launcher encoding.');
    const edited=parse(text);
    return edited===text?input:Buffer.concat([input.subarray(0,bom),encode(edited)]);
}

function readSafe(file) {
    const entry=fs.lstatSync(file,{throwIfNoEntry:false});
    if (!entry) return null;
    if (!entry.isFile() || entry.isSymbolicLink() || entry.nlink!==1 || entry.size>maxBytes)
        throw new Error('Unsafe launcher or backup path.');
    const data=fs.readFileSync(file);
    if(data.length>maxBytes) throw new Error('Launcher or backup is unusually large.');
    return data;
}

// Only the runner's exact bin/launch.ps1 and fixed backup are managed.
// Backup and replacement are staged in the same journal as the installation.
export function planLauncherTouchpad(action,root,receipt,transaction,preparations,parse) {
    const {file,backup}=launcherPaths(root);
    const result={receipt, message:'', verify(){}};
    const note=message=>{result.message='\n'+message;return result;};
    const warning=reason=>note('Touchpad launcher unchanged: '+reason);
    if(action==='uninstall'&&!receipt)return result;
    let original, saved, next;
    try {
        if(!fs.existsSync(path.dirname(file)))return warning('bin/launch.ps1 not found; configure map manually if supported.');
        assertUnredirectedPaths([file,backup]);
        original=readSafe(file);
        saved=readSafe(backup);
        if(receipt) {
            if(!hexHash(receipt.original)||!hexHash(receipt.patched)||!original||!saved||
                sha(original)!==receipt.patched||sha(saved)!==receipt.original)
                return warning('launcher or backup changed; preserved for manual review.');
            if(action!=='uninstall')return note('Touchpad map mode already configured (verified backup retained).');
            next=saved;
        } else {
            if(action==='uninstall')return result;
            if(!original)return warning('bin/launch.ps1 not found; configure map manually if supported.');
            if(saved)return warning('unregistered backup exists; preserved for manual review.');
            next=configureLauncher(original,parse);
            if(next.equals(original))return note('Touchpad map mode already configured; no changes made.');
        }
    } catch(error) {
        return warning(String(error.message).split(/\r?\n/)[0]);
    }
    // Validate again immediately before commit, including absence of a new backup.
    result.verify=()=>{
        assertUnredirectedPaths([file,backup]);
        const now=readSafe(file), currentBackup=readSafe(backup);
        if(!now||!now.equals(original)||(saved?!currentBackup||!currentBackup.equals(saved):currentBackup!==null))
            throw new Error('Launcher or backup changed while preparing setup. Try again.');
    };
    const stageBytes=(destination,bytes)=>{
        const stage=transaction.stage(destination);
        preparations.push(()=>fs.writeFileSync(stage,bytes,{flag:'wx'}));
        transaction.move(stage,destination,sha(bytes));
    };
    if(action==='uninstall') {
        transaction.move(file,transaction.hold(file),sha(original));
        stageBytes(file,next);
        transaction.move(backup,transaction.hold(backup),sha(saved));
        result.receipt=undefined;
        return note('Restored original touchpad launcher.');
    }
    stageBytes(backup,original);
    transaction.move(file,transaction.hold(file),sha(original));
    stageBytes(file,next);
    result.receipt={original:sha(original),patched:sha(next)};
    return note('Configured Sony touchpad map mode in bin/launch.ps1; original launcher backed up.');
}
