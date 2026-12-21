// SPDX-License-Identifier: GPL-3.0-or-later
import assert from 'node:assert/strict';
import { diagnosticReport } from '../installer/src/audio-setup.mjs';
const fixture = {snapshot:'',spatial:'',metadata:'',viceHook:'',loader:'',installed:false,viceHookPresent:false};
const versionKey = 'SPOTIFY_RADIO_SETUP_VERSION', hashKey = 'SPOTIFY_RADIO_SETUP_SHA256';
const previousVersion = process.env[versionKey], previousHash = process.env[hashKey];
try {
    delete process.env[versionKey]; delete process.env[hashKey];
    assert.equal(diagnosticReport(fixture).setup,null);
    assert.equal(diagnosticReport(fixture).setupBuildSha256,null);
    const digest = 'ab'.repeat(32);
    process.env[hashKey]=digest;
    for (const version of ['2.0.1-beta.1','2.0.1-beta.2','2.0.1','2.1.0-rc.1+build.2']) {
        process.env[versionKey]=version;
        const report=diagnosticReport(fixture);
        assert.equal(report.setup,version);
        assert.equal(report.setupBuildSha256,digest);
        assert.equal(report.format,'spotify-radio-setup-diagnostics/1');
    }
    process.env[versionKey]='C:\\private\\path';
    process.env[hashKey]='not a digest';
    assert.equal(diagnosticReport(fixture).setup,null);
    assert.equal(diagnosticReport(fixture).setupBuildSha256,null);
    const compat = diagnosticReport({...fixture, runnerProfile:'more-better',
        viceHook:'[radio-build] component=vicehook version=2.1.0-alpha.6\n' +
            '[RadioCompatibility] Accepted verified More Better TTAS lock (0.8.1 Zen 5).\n' +
            '[RadioCompatibility] Duplicate radio callback ignored (process already claimed).\n' +
            '[RadioTrial] Replaced WKTT at runtime'});
    assert.equal(compat.compatibility.runner,'more-better');
    assert.equal(compat.compatibility.verifiedMoreBetterLock,true);
    assert.equal(compat.compatibility.duplicateRadioCallback,true);
    assert.equal(compat.compatibility.stationRegistered,true);
    assert.equal(compat.compatibility.signatureRejected,false);
    const rejected = diagnosticReport({...fixture,
        viceHook:'[RadioCompatibility] TTAS-style entry found, but runner executable SHA-256 is not a supported release.\n' +
            '[SpotifyRadio] Required build signatures or natives are unavailable.'});
    assert.equal(rejected.compatibility.unverifiedMoreBetterHost,true);
    assert.equal(rejected.compatibility.signatureRejected,true);
    assert.equal(rejected.compatibility.verifiedMoreBetterLock,false);
    assert.equal(rejected.compatibility.stationRegistered,false);
    console.log('Diagnostic version and build identity regression tests passed.');
} finally {
    if(previousVersion===undefined)delete process.env[versionKey];else process.env[versionKey]=previousVersion;
    if(previousHash===undefined)delete process.env[hashKey];else process.env[hashKey]=previousHash;
}

