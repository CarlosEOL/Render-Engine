// Run after relief.mjs. Input files are the unmodified DataSF CSV exports.
import { createReadStream, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { createInterface } from 'node:readline';
import { deflateSync } from 'node:zlib';
import { landmarks } from './landmarks.mjs';
import { loadElevation } from './relief.mjs';

const [, , source, destination] = process.argv;
if (!source || !destination) throw new Error('Usage: node prepare_city.mjs <source folder> <asset folder>');
const terrain = loadElevation(join(destination, 'relief.png'));
// Piers and roads over water rest at the waterline, above the seabed.
const elevation = (lon,lat) => Math.max(0,terrain(lon,lat));
const tileSize = 256, tiles = new Map();
const radius = 6371000, rad = Math.PI / 180, phi = 37.7749 * rad;
const counts = { records: 0, shells: 0, replaced: 0, collapsed: 0, footprints: 0, alternateHeights: 0,
    estimatedHeights: 0, components: 0, streets: 0, segments: 0 };

// East and south axes in the engine's spherical Earth frame. Vertical
// curvature is applied once at mesh construction, never baked into heights.
function local([lon, lat]) {
    const angle = (lon + 122.4194) * rad, rho = radius * Math.cos(lat * rad);
    return [rho * Math.sin(angle), rho * Math.cos(angle) * Math.sin(phi) - radius * Math.sin(lat * rad) * Math.cos(phi)];
}
function tileAt(x, z) {
    const column = Math.floor(x / tileSize), row = Math.floor(z / tileSize);
    const index = column + '/' + row;
    if (!tiles.has(index)) tiles.set(index, { column, row, buildings: [], roads: [] });
    return tiles.get(index);
}
function writePoint(data, offset, tile, [x,z]) {
    data.writeInt16LE(Math.round((x - tile.column * tileSize) * 8), offset);
    data.writeInt16LE(Math.round((z - tile.row * tileSize) * 8), offset + 2);
}
function mean(points) {
    const sum = points.reduce(([x,z],[a,b]) => [x+a,z+b], [0,0]);
    return sum.map(v => v / points.length);
}
function extrude(points, key, ground, height) {
    const tile = tileAt(...mean(points));
    const data = Buffer.allocUnsafe(10 + 4 * points.length);
    data.writeUInt32LE(key);
    data.writeInt16LE(Math.round(ground * 10), 4);
    data.writeUInt16LE(Math.round(height * 100), 6);
    // Many surveyed points are separated by millimetres. Drop zero-length
    // edges only after mapping into the renderer's 1/8 metre tile grid.
    let n = 0;
    for (const point of points) {
        const offset = 10 + 4 * n;
        writePoint(data, offset, tile, point);
        if (!n || data.readUInt32LE(offset) !== data.readUInt32LE(offset - 4)) ++n;
    }
    if (n && data.readUInt32LE(10) === data.readUInt32LE(6 + 4 * n)) --n;
    // Some multipart features include slivers narrower than the tile grid.
    let area = 0;
    for (let i=0; i<n; ++i) {
        const a = 10+4*i, b = 10+4*((i+1)%n);
        area += data.readInt16LE(a)*data.readInt16LE(b+2)-data.readInt16LE(a+2)*data.readInt16LE(b);
    }
    if (key < 0x80000000 && Math.abs(area) < 3) { ++counts.collapsed; return false; }
    if (n < 3 || n > 2048 || !Number.isFinite(ground + height) || height <= 0)
        throw new Error('Invalid building ' + key);
    data.writeUInt16LE(n, 8);
    if (height > 35 || key >= 0x80000000) tile.skyline = true;
    tile.buildings.push(data.subarray(0, 10 + n * 4));
    return true;
}

function inside([x,z], polygon) {
    let odd = false;
    for (let i=0, j=polygon.length-1; i<polygon.length; j=i++) {
        const [a,b] = polygon[i], [c,d] = polygon[j];
        if ((b > z) !== (d > z) && x < a + (z-b)*(c-a)/(d-b)) odd = !odd;
    }
    return odd;
}
const sites = new Map();
landmarks((lon,lat,plan,base,height,shade,name,plain) => {
    const [x,z] = local([lon,lat]);
    if (!sites.has(name)) sites.set(name, { x, z, ground: elevation(lon,lat), plans: [] });
    const site = sites.get(name);
    const points = plan.map(([dx,dz]) => [x+dx,z+dz]);
    if (base === 0) site.plans.push(points);
    // Bit 31 retains the custom outline at skyline distance. Bit 30
    // suppresses window lighting on solid ornament, masts and domes.
    const key = 0x80000000 + (plain ? 0x40000000 : 0) + counts.components * 256 + Math.round(shade * 255);
    extrude(points, key, site.ground + base, height);
    ++counts.components;
});
function replaced(points) {
    const center = mean(points);
    for (const [name,site] of sites) {
        if (Math.abs(site.x-center[0]) > 250 || Math.abs(site.z-center[1]) > 250) continue;
        // Sutro's original triangular lattice is split across several
        // separate small footprints, each containing the same tall mast.
        if (name === 'Sutro Tower' && Math.hypot(site.x-center[0],site.z-center[1]) < 33) return true;
        // Match either containment direction so a tower on a large original
        // podium is not extruded twice. Adjacent lots remain untouched.
        if (inside([site.x,site.z],points) ||
            site.plans.some(plan => inside(center,plan) || inside(mean(plan),points))) return true;
    }
    return false;
}

async function rows(filename, handle) {
    const lines = createInterface({input:createReadStream(join(source,filename)), crlfDelay:Infinity});
    let header;
    for await (const line of lines) {
        if (!line) continue;
        // DataSF exports both quoted strings (including WKT commas) and
        // unquoted empty fields. Reject a changed column layout explicitly.
        const fields = Array.from(line.matchAll(/(?:^|,)(?:"((?:[^"]|"")*)"|([^,]*))/g), m => m[1] ?? m[2]);
        if (!header) { header = new Map(fields.map((name,i) => [name,i])); continue; }
        if (fields.length !== header.size) throw new Error('Malformed record in ' + filename);
        handle(name => {
            if (!header.has(name)) throw new Error('Missing column ' + name);
            return fields[header.get(name)];
        });
    }
}
const positions = text => text.trim().split(/\s*,\s*/).map(p => p.split(/\s+/).map(Number));
await rows('buildings.csv', field => {
    ++counts.records;
    const wkt = field('shape');
    // Each (( opens a shell. Interior rings cannot be expressed by
    // the single-outline mesh format and are covered by the roof.
    for (const match of wkt.matchAll(/\(\(\s*([^()]+)\)/g)) {
        ++counts.shells;
        const ring = positions(match[1]);
        ring.pop(); // WKT closes the polygon explicitly
        const points = ring.map(local);
        if (replaced(points)) { ++counts.replaced; continue; }
        const ground = elevation(...mean(ring));
        let height = Number(field('hgt_median_m'));
        if (height < 1 || !Number.isFinite(height)) {
            // Secondary LiDAR estimate, then original survey in feet.
            height = [Number(field('gnd1st_delta')), Number(field('hgt_meancm')) / 100,
                (Number(field('p2010_zmaxn88ft')) - Number(field('p2010_zminn88ft'))) * .3048]
                .find(h => h >= 1 && h < 400);
            if (height) ++counts.alternateHeights;
            else { height = 3; ++counts.estimatedHeights; }
        }
        if (extrude(points, Number(field('area_id')), ground, height)) ++counts.footprints;
    }
});

const mix = ([x,y],[a,b],t) => [x+(a-x)*t,y+(b-y)*t];
await rows('streets.csv', field => {
    if (field('active') !== 'true' || /^(PAPER|PSEUDO|UPROW)/.test(field('layer'))) return;
    for (const match of field('line').matchAll(/\(([^()]+)\)/g)) {
        const path = positions(match[1]);
        // The two bridge decks are independent meshes. I-80's survey
        // centerlines would otherwise paint duplicate roads on the bay.
        if (/^I-80 (EAST|WEST)BOUND$/.test(field('streetname')) && path.every(([lon]) => lon > -122.3882)) continue;
        ++counts.streets;
        for (let i=1; i<path.length; ++i) {
            const a = local(path[i-1]), b = local(path[i]);
            const length = Math.hypot(b[0]-a[0], b[1]-a[1]);
            if (length < .2) continue;
            // Subdivide to follow the elevation grid on steep streets.
            const n = Math.ceil(length / 10);
            for (let j=0; j<n; ++j) {
                const tile = tileAt(...mix(a,b,(j+.5)/n));
                const road = Buffer.allocUnsafe(12);
                for (let k=0; k<2; ++k) {
                    const t = (j+k)/n;
                    writePoint(road, 4*k, tile, mix(a,b,t));
                    road.writeInt16LE(Math.round(4*elevation(...mix(path[i-1],path[i],t))), 8+2*k);
                }
                tile.roads.push(road);
                ++counts.segments;
            }
        }
    }
});

if (counts.records < 170000 || counts.shells < counts.records || counts.streets < 14000 ||
    counts.footprints < 170000 || counts.estimatedHeights > counts.records * .05)
    throw new Error('Incomplete city coverage ' + JSON.stringify(counts));

// Match Renderer::Build and Envelope using the actual quantized ring.
// The first longest edge sets the width direction, even for tied edges.
function envelope(tile, data) {
    const n = data.readUInt16LE(8);
    const points = Array.from({length:n}, (_,i) =>
        [data.readInt16LE(10+4*i)/8, data.readInt16LE(12+4*i)/8]);
    let area = 0;
    for (let i=0; i<n; ++i) {
        const [x,z] = points[i], [a,b] = points[(i+1)%n];
        area += x*b-z*a;
    }
    if (area < 0) points.reverse();
    let tx = 1, tz = 0, longest = 0;
    for (let i=0; i<n; ++i) {
        const [x,z] = points[i], [a,b] = points[(i+1)%n];
        const dx = a-x, dz = b-z, squared = dx*dx+dz*dz;
        if (squared > longest) {
            longest = squared;
            tx = dx / Math.sqrt(squared);
            tz = dz / Math.sqrt(squared);
        }
    }
    let left = Infinity, right = -Infinity, near = Infinity, far = -Infinity;
    for (const [x,z] of points) {
        const u = x*tx + z*tz, v = z*tx - x*tz;
        left = Math.min(left,u); right = Math.max(right,u);
        near = Math.min(near,v); far = Math.max(far,v);
    }
    const u = (left+right)/2, v = (near+far)/2;
    const east = tile.column*tileSize + u*tx - v*tz;
    const south = tile.row*tileSize + u*tz + v*tx;
    const halfWidth = (right-left)/2, halfDepth = (far-near)/2;
    const squared = east*east + south*south;
    const sag = -squared / (radius + Math.sqrt(radius*radius - squared));
    const shade = ((Math.imul(data.readUInt32LE(0)+tile.row*733,1664525)+1013904223) >>> 24)/255;
    return [east,south,data.readInt16LE(4)/10+sag,data.readUInt16LE(6)/100,
        tx*halfWidth,tz*halfWidth,halfDepth,shade];
}

const header = Buffer.alloc(12 + 20*tiles.size);
header.write('SF02');
header.writeUInt32LE(tiles.size,4);
header.writeUInt32LE(tileSize,8);
const blocks = [header];
const boxes = Buffer.allocUnsafe(counts.footprints * 32);
let boxBytes = 0;
let index = 12, offset = header.length;
for (const tile of tiles.values()) {
    const raw = Buffer.concat([...tile.buildings,...tile.roads]);
    if (raw.length > 1048576 || tile.buildings.length > 6000 || tile.roads.length > 5000)
        throw new Error('City tile exceeds decoder capacity');
    const data = deflateSync(raw);
    header.writeInt16LE(tile.column,index);
    header.writeInt16LE(tile.row,index+2);
    header.writeUInt32LE(tile.buildings.length + (tile.skyline ? 0x80000000 : 0),index+4);
    header.writeUInt32LE(tile.roads.length,index+8);
    header.writeUInt32LE(offset,index+12);
    header.writeUInt32LE(data.length,index+16);
    blocks.push(data);
    // Skyline tiles retain full meshes at distance. Other tiles have one
    // instanced box per building, ordered exactly like the tile payload.
    if (!tile.skyline) for (const building of tile.buildings) {
        for (const value of envelope(tile,building)) boxBytes = boxes.writeFloatLE(value,boxBytes);
    }
    index += 20;
    offset += data.length;
}
// The compressed instance stream follows the final indexed tile.
blocks.push(deflateSync(boxes.subarray(0,boxBytes)));
const archive = Buffer.concat(blocks);
writeFileSync(join(destination,'city.bin'), archive);
console.log({...counts, landmarks:sites.size, tiles:tiles.size, boxes:boxBytes/32, bytes:archive.length});
