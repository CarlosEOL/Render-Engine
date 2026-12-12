// Usage: node assets/sf/relief.mjs build/sf/source assets/sf
// DataSF CSV exports: shoreline.csv, contours.csv and buildings.csv.
import { createReadStream, readFileSync, writeFileSync } from 'node:fs';
import { createInterface } from 'node:readline';
import { join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { crc32, deflateSync, inflateSync, gunzipSync } from 'node:zlib';

const size = 4096, count = size * size, stride = size * 4 + 1;
const xPixel = lon => (lon + 122.6225) * (size / .37) - .5;
const yPixel = lat => (37.9125 - lat) * (size / .29) - .5;
const clamp = (v, hi) => Math.max(0, Math.min(v, hi));
const lines = file => createInterface({ input: createReadStream(file), crlfDelay: Infinity });

// This loader is specific to the single-IDAT unfiltered RGBA file below.
export function loadElevation(file) {
    const png = readFileSync(file);
    if (png.readUInt32BE(16) !== size || png.readUInt32BE(20) !== size || png.toString('ascii',37,41) !== 'IDAT')
        throw new Error('Unexpected SF terrain file');
    const raw = inflateSync(png.subarray(41, 41 + png.readUInt32BE(33)));
    if (raw.length !== size * stride) throw new Error('Truncated SF terrain file');
    const at = (x,y) => (raw.readUInt16BE(1 + stride * y + 4 * x) - 12000) * .25;
    return (lon,lat) => {
        const x = xPixel(lon), y = yPixel(lat);
        if (x < 0 || x >= size-1 || y < 0 || y >= size-1) return 0;
        const i = Math.floor(x), j = Math.floor(y), u = x-i, v = y-j;
        return (1-v)*((1-u)*at(i,j)+u*at(i+1,j)) + v*((1-u)*at(i,j+1)+u*at(i+1,j+1));
    };
}

function shoreline(file) {
    const water = new Uint8Array(count).fill(255);
    const rows = Array.from({length:size}, () => []);
    for (const ring of readFileSync(file,'utf8').matchAll(/\(([^()]+)\)/g)) {
        let a,b;
        for (const pair of ring[1].matchAll(/(-?[\d.]+) ([\d.]+)/g)) {
            const x = xPixel(+pair[1]), y = yPixel(+pair[2]);
            if (a !== undefined) {
                const last = Math.min(size,Math.ceil(Math.max(y,b)));
                for (let j = Math.max(0,Math.ceil(Math.min(y,b))); j < last; ++j)
                    rows[j].push(a + (x-a)*(j-b)/(y-b));
            }
            a=x; b=y;
        }
    }
    rows.forEach((row,j) => {
        row.sort((a,b)=>a-b);
        if (row.length % 2) throw new Error('Unclosed shoreline');
        for (let i=0; i<row.length; i+=2)
            water.fill(0, j*size+clamp(Math.ceil(row[i]),size), j*size+clamp(Math.ceil(row[i+1]),size));
    });
    return water;
}

// Solve a smooth height field between contour constraints. Coarse levels
// propagate values through wide, flat areas before fine-scale relaxation.
function interpolate(sum, weight, width) {
    const n = width*width, half = width/2;
    const field = new Float32Array(n);
    if (width > 1) {
        const total = new Float32Array(n/4), mass = new Float32Array(n/4);
        for (let y=0; y<width; ++y) for (let x=0; x<width; ++x) {
            const i = y*width+x, j = (y>>1)*half + (x>>1);
            total[j] += sum[i]; mass[j] += weight[i];
        }
        const base = interpolate(total,mass,half);
        for (let y=0; y<width; ++y) for (let x=0; x<width; ++x)
            field[y*width+x] = base[(y>>1)*half+(x>>1)];
    }
    for (let i=0; i<n; ++i) if (weight[i]) field[i] = sum[i]/weight[i];
    for (let step=0; step<12; ++step) {
        for (let i=width+1; i<n-width-1; ++i) {
            if (weight[i] || i%width===0 || i%width===width-1) continue;
            field[i] = .25*(field[i-1]+field[i+1]+field[i-width]+field[i+width]);
        }
    }
    return field;
}

// Approximate distance to the final shoreline, including Marin and islands
// outside the municipal survey. A texel spans roughly eight metres here.
function bathymetry(raw, distance) {
    const step=8, diagonal=Math.SQRT2*step;
    distance.fill(Infinity);
    for (let y=1; y<size-1; ++y) for (let x=1; x<size-1; ++x)
        distance[y*size+x]=raw[y*stride+4*x+3]>=128 ? Infinity : 0;
    for (let i=size+1; i<count-size-1; ++i) if (distance[i] && i%size && i%size!==size-1)
        distance[i]=Math.min(step+Math.min(distance[i-size],distance[i-1]),
            diagonal+Math.min(distance[i-size-1],distance[i-size+1]));
    for (let i=count-size-2; i>size; --i) if (distance[i] && i%size && i%size!==size-1)
        distance[i]=Math.min(distance[i],step+Math.min(distance[i+size],distance[i+1]),
            diagonal+Math.min(distance[i+size-1],distance[i+size+1]));
    for (let y=1; y<size-1; ++y) for (let x=1; x<size-1; ++x) {
        const i=y*size+x, p=1+y*stride+4*x;
        if (!distance[i]) continue;
        // Shore is halfway between land and water texel centres. Taper the
        // coarse regional samples at the beach and fill shallow/flat gaps
        // with an estimated shelf where the coastline is undersampled.
        const offshore=distance[i]-.5*step;
        const shelf=Math.min(.10*offshore,1.75+.013*offshore,5);
        const depth=Math.min(.25*offshore,Math.max(shelf,(12000-raw.readUInt16BE(p))*.25));
        raw.writeUInt16BE(12000-Math.round(depth*4),p);
    }
}

async function generate(source, destination) {
    const region = gunzipSync(readFileSync(join(source,'N37W123.hgt.gz')));
    if (region.length !== 3601*3601*2) throw new Error('Invalid regional elevation grid');
    function regionalHeight(lon, lat) {
        const u=(lon+123)*3600, v=(38-lat)*3600;
        const x=Math.floor(u), y=Math.floor(v);
        const row = j => {
            const p=2*(j*3601+x);
            return region.readInt16BE(p)*(1-(u-x))+region.readInt16BE(p+2)*(u-x);
        };
        return row(y)*(1-(v-y))+row(y+1)*(v-y);
    }
    const water = shoreline(join(source,'shoreline.csv'));
    const sum = new Float32Array(count), weight = new Uint32Array(count);
    for await (const row of lines(join(source,'contours.csv'))) {
        const h = Number(row.split('"',5)[3]) * .3048;
        if (!Number.isFinite(h)) continue;
        for (const line of row.matchAll(/\(([^()]+)\)/g)) {
            let a,b;
            for (const pair of line[1].matchAll(/(-?[\d.]+) ([\d.]+)/g)) {
                const x = xPixel(+pair[1]), y = yPixel(+pair[2]);
                if (a !== undefined) {
                    const steps = Math.ceil(Math.max(Math.abs(x-a),Math.abs(y-b))*1.5);
                    for (let j=1; j<=steps; ++j) {
                        const u = Math.round(a+(x-a)*j/steps), v = Math.round(b+(y-b)*j/steps);
                        if (u<0 || v<0 || u>=size || v>=size) continue;
                        const i = v*size+u;
                        if (!water[i]) {sum[i]+=h; ++weight[i];}
                    }
                }
                a=x; b=y;
            }
        }
    }
    // Infer the local SF vertical datum to NAVD88 shift from the median
    // difference across lidar-sampled buildings touching contour pixels.
    const differences = [], samples = [];
    for await (const row of lines(join(source,'buildings.csv'))) {
        // Nullable columns are empty, unquoted CSV fields. Parse through
        // gnd_mediancm and stop before the much longer geometry column.
        const fields = row.matchAll(/(?:^|,)(?:"((?:[^"]|"")*)"|([^,]*))/g);
        let ground;
        for (let i=0; i<=15; ++i) {
            const field=fields.next().value;
            ground=field?.[1] ?? field?.[2];
        }
        const h = Number(ground) / 100;
        if (!Number.isFinite(h) || h<=0 || h>300) continue;
        let x=0, y=0, n=0;
        for (const pair of row.matchAll(/(-122\.\d+) (37\.\d+)/g)) {
            x+=+pair[1]; y+=+pair[2]; ++n;
        }
        if (!n) continue;
        const u=Math.round(xPixel(x/n)), v=Math.round(yPixel(y/n)), i=v*size+u;
        if (u<0 || v<0 || u>=size || v>=size || water[i]) continue;
        samples.push([i,h]);
        if (weight[i]) differences.push(h-sum[i]/weight[i]);
    }
    if (differences.length < 5000) throw new Error('Missing lidar / contour overlap');
    differences.sort((a,b)=>a-b);
    const offset = differences[Math.floor(differences.length/2)];
    console.log('Contour datum shift (m)',offset,'matches',differences.length);
    for (let i=0;i<count;++i) if (weight[i]) {
        sum[i]=Math.max(.5,sum[i]/weight[i]+offset);
        weight[i]=1;
    }
    for (const [i,h] of samples) {
        if (weight[i] && Math.abs(h-sum[i]/weight[i])>4) continue;
        sum[i]+=h; ++weight[i];
    }
    const terrain = interpolate(sum,weight,size);
    const distance = water.slice();
    for (let i=size+1; i<count-size-1; ++i) if (distance[i])
        distance[i]=Math.min(255,1+Math.min(distance[i-size],distance[i-1]));
    for (let i=count-size-2; i>size; --i) if (distance[i])
        distance[i]=Math.min(distance[i],1+Math.min(distance[i+size],distance[i+1]));
    const raw=Buffer.alloc(size*stride);
    let land=0, peak=0;
    for (let y=1; y<size-1; ++y) for (let x=1; x<size-1; ++x) {
        const i=y*size+x, p=1+y*stride+x*4;
        // Blend into actual regional elevations beyond the municipal shoreline.
        // The global ocean mask alone cannot resolve the narrow Golden Gate.
        const lat=37.9125-.29*(y+.5)/size, lon=-122.6225+.37*(x+.5)/size;
        const regionHeight=regionalHeight(lon,lat);
        const alpha=clamp(Math.min(x,y,size-1-x,size-1-y)/130,1);
        const city=clamp((90-distance[i])/55,1)*clamp((lat-37.707)/.0011,1);
        const local = (4*terrain[i]+terrain[i+1]+terrain[i-1]+terrain[i-size]+terrain[i+size])*.125;
        const sea=water[i]*city+255*clamp(.5-regionHeight,1)*(1-city);
        const h = sea>=127.5 ? regionHeight : local*city+regionHeight*(1-city);
        raw.writeUInt16BE(12000+Math.round(Math.max(-1000,Math.min(h,1200))*4),p);
        raw[p+2]=Math.round(sea); raw[p+3]=Math.round(255*alpha);
        if (!water[i]) { ++land; peak=Math.max(peak,h); }
    }
    bathymetry(raw,sum);
    console.log('Land pixels',land,'peak (m)',peak);
    if (land<1700000 || land>2100000 || peak<260 || peak>320) throw new Error('Invalid SF terrain range');
    function chunk(name,data) {
        const type=Buffer.from(name), header=Buffer.alloc(8), crc=Buffer.alloc(4);
        header.writeUInt32BE(data.length); type.copy(header,4);
        crc.writeUInt32BE(crc32(data,crc32(type)));
        return Buffer.concat([header,data,crc]);
    }
    const header=Buffer.alloc(13);
    header.writeUInt32BE(size); header.writeUInt32BE(size,4);
    header[8]=8; header[9]=6;
    writeFileSync(join(destination,'relief.png'),Buffer.concat([
        Buffer.from([137,80,78,71,13,10,26,10]),chunk('IHDR',header),
        chunk('IDAT',deflateSync(raw,{level:8})),chunk('IEND',Buffer.alloc(0)),
    ]));
}

if (process.argv[1] && resolve(process.argv[1]) === fileURLToPath(import.meta.url))
    await generate(process.argv[2],process.argv[3]);
