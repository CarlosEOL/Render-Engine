// Standalone archive checks. No source CSVs, graphics context or network required.
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {inflateSync} from 'node:zlib';
import {fileURLToPath} from 'node:url';
import {loadElevation} from '../assets/sf/relief.mjs';
import {landmarks} from '../assets/sf/landmarks.mjs';

const file = name => fileURLToPath(new URL('../assets/sf/' + name, import.meta.url));
const archive = readFileSync(file('city.bin'));
const tiles = archive.readUInt32LE(4);
assert.equal(archive.toString('ascii',0,4), 'SF02');
assert.equal(archive.readUInt32LE(8), 256);
const heightAt = loadElevation(file('relief.png'));
const anchors = new Map();
landmarks((lon,lat,outline,base,height,shade,name) => {
    assert.ok(outline.length >= 3 && height > 0 && shade >= 0 && shade <= 1);
    anchors.set(name, Math.max(anchors.get(name) || 0, base+height));
});
assert.ok(anchors.size >= 29);
assert.ok(Math.abs(anchors.get('Salesforce Tower')-326.1) < .1);
assert.ok(Math.abs(anchors.get('Transamerica Pyramid')-260) < .1);
assert.ok(heightAt(-122.44639,37.75444) > 240);
// Signed seafloor elevation is the same source used by the swim controller.
assert.ok(heightAt(-122.49653,37.78732)>0);
assert.ok(heightAt(-122.49653,37.787532)<-1.48);
assert.ok(heightAt(-122.49653,37.788948)<-3.5);
assert.ok(heightAt(-122.515,37.766)<-3.5 && heightAt(-122.391,37.795)<-3.5);
assert.ok(heightAt(-122.47850,37.81973) < 0);

let offset = 12 + 20*tiles, buildings = 0, roads = 0, landmarkParts = 0;
const distant = [];
const cells = new Set();
for (let i=0; i<tiles; i++) {
    const p = 12 + i*20;
    const x = archive.readInt16LE(p), z = archive.readInt16LE(p+2);
    const key = x + '/' + z;
    assert.ok(!cells.has(key));
    cells.add(key);
    const packed = archive.readUInt32LE(p+4), skyline = packed >>> 31;
    const count = packed & 0x7fffffff, lines = archive.readUInt32LE(p+8);
    assert.equal(archive.readUInt32LE(p+12),offset);
    const end = offset + archive.readUInt32LE(p+16);
    const data = inflateSync(archive.subarray(offset,end),{maxOutputLength:1048576});
    offset = end;
    let pos = 0, priority = false;
    for (let j=0; j<count; j++) {
        const landmark = data.readUInt32LE(pos) >>> 31;
        const height = data.readUInt16LE(pos+6)/100, n = data.readUInt16LE(pos+8);
        assert.ok(n>=3 && n<=2048 && height>0 && height<650);
        if (landmark || height>35) priority = true;
        if (!skyline) distant.push(height);
        landmarkParts += landmark;
        pos += 10 + 4*n;
    }
    assert.equal(priority,!!skyline);
    assert.equal(pos + 12*lines, data.length);
    buildings += count;
    roads += lines;
}
const boxes = inflateSync(archive.subarray(offset),{maxOutputLength:32*distant.length});
assert.equal(boxes.length,32*distant.length);
for (let i=0; i<distant.length; i++) {
    const get = k => boxes.readFloatLE(32*i+4*k);
    assert.ok(Math.abs(get(3)-distant[i]) < .001);
    assert.ok(Math.hypot(get(4),get(5))>0 && get(6)>0 && get(7)>=0 && get(7)<=1);
}
assert.ok(buildings>170000 && roads>200000 && landmarkParts>500);
console.log({tiles,buildings,landmarkParts,roads,distant:distant.length});
