// Geographic anchors and architectural heights in metres. Facades, setbacks,
// plan outlines and intermediate levels are simplified for the city renderer.
// Downtown positions and heights: https://en.wikipedia.org/wiki/List_of_tallest_buildings_in_San_Francisco
// Salesforce: https://www.conservation.ca.gov/cgs/documents/program-smi/seminar/SMIP18-Proceedings.pdf#page=136
// Pyramid: https://pubs.usgs.gov/of/1989/0568/report.pdf#page=10
// Hall and Ferry: https://tile.loc.gov/storage-services/master/pnp/habshaer/ca/ca0600/ca0633/data/ca0633data.pdf#page=7
// https://tile.loc.gov/storage-services/master/pnp/habshaer/ca/ca0600/ca0641/data/ca0641data.pdf#page=7
// https://legacy.seaonc.org/structure/ferry-building/
// https://legacy.seaonc.org/structure/coit-tower/
// https://ohp.parks.ca.gov/pages/1067/files/CHL_San%20Francisco_Palace%20of%20Fine%20Arts.pdf#page=5
// https://www.sutrotower.com/about

const tau = 2 * Math.PI;
const rectangle = (w, d) => [[-w/2,-d/2], [w/2,-d/2], [w/2,d/2], [-w/2,d/2]];
function circle(radius, sides = 20) {
    return Array.from({length:sides}, (_, i) =>
        [radius * Math.cos(i*tau/sides), radius * Math.sin(i*tau/sides)]);
}

// The final flag identifies unglazed surfaces (drums, columns, spires).
// Local +x points east and +z points south before rotating about the anchor.
export function landmarks(add) {
    function building(name, lon, lat, angle = 0) {
        const a = angle * Math.PI / 180, c = Math.cos(a), s = Math.sin(a);
        return (shape, bottom, top, shade, plain = false, x = 0, z = 0) => {
            const outline = shape.map(([u,v]) => [(u+x)*c-(v+z)*s, (u+x)*s+(v+z)*c]);
            add(lon, lat, outline, bottom, top-bottom, shade, name, plain);
        };
    }

    // The tower starts tapering above L27. Round the plan with a superellipse
    // and let the crown progressively reveal its lighter metal screen.
    const salesforce = building('Salesforce Tower', -122.3969, 37.7899, -37);
    function towerPlan(y) {
        const t = Math.max(0, (y-120)/206.1);
        const half = 25.45 - 6.8*t*t;
        return circle(1, 24).map(pt => pt.map(v => half * Math.sign(v) * Math.pow(Math.abs(v), .54 + .26*t)));
    }
    salesforce(towerPlan(0), 0, 120, .94);
    for (let i=0; i<28; ++i) {
        const y = 120 + i*6;
        salesforce(towerPlan(y+3), y, y+6, .94);
    }
    for (let i=0; i<8; ++i) {
        const y = 288 + 4.5*i;
        salesforce(towerPlan(y+2), y, y+4.5, .76 - .026*i, true);
    }
    salesforce(towerPlan(326), 324, 326.1, .58, true);

    const pyramid = building('Transamerica Pyramid', -122.40279, 37.795167, -10);
    pyramid(rectangle(44,44), 0, 8, .45);
    // Fine steps maintain the uninterrupted silhouette at skyline distances.
    for (let y=8; y<260; y+=2) {
        const width = Math.max(1.2, 53 * (260-y)/252);
        pyramid(rectangle(width,width), y, y+2, y<198 ? .64 : .58, y>=198);
    }
    for (const sign of [-1,1]) {
        pyramid(rectangle(9,9), 96, 189, .57, true, sign*11);
        pyramid(rectangle(6,8), 189, 195, .57, true, sign*10);
    }

    const ferry = building('Ferry Building', -122.393561, 37.795429, -37);
    ferry(rectangle(45.7,201.2), 0, 13, .34);
    ferry(rectangle(47,203), 13, 15, .61, true);
    ferry(rectangle(16,198), 15, 18, .36, true);
    ferry(rectangle(11,195), 18, 20, .9, true);
    for (const end of [-90,90]) ferry(rectangle(44,20), 15, 21, .52, false, 0, end);
    ferry(rectangle(17,17), 15, 38, .47, true, -12);
    ferry(rectangle(18,18), 38, 40, .58, true, -12);
    ferry(rectangle(16,16), 40, 50, .34, true, -12);
    ferry(rectangle(18,18), 50, 52, .56, true, -12);
    ferry(rectangle(13,13), 52, 61, .48, false, -12);
    ferry(rectangle(15,15), 61, 63, .61, true, -12);
    ferry(circle(5,8), 63, 68, .45, true, -12);
    ferry(circle(3,8), 68, 71, .3, true, -12);
    ferry(circle(1,8), 71, 74.7, .44, true, -12);

    const coit = building('Coit Tower', -122.405806, 37.802619);
    coit(circle(11.4), 0, 6, .58, true);
    coit(circle(9.8), 6, 8, .51, true);
    coit(circle(6.4), 8, 55, .59, true);
    for (const [x,z] of circle(6.1,8)) {
        coit(circle(1,8), 8, 55, .62, true, x,z);
        coit(circle(1,8), 55, 62, .58, true, x,z);
    }
    coit(circle(7.3), 53, 55, .57, true);
    coit(circle(7.3), 62, 64, .6, true);

    const hall = building('San Francisco City Hall', -122.419265, 37.77926, -9);
    hall(rectangle(78,118.9), 0, 20, .39);
    hall(rectangle(80,119), 20, 22, .57, true);
    for (const z of [-48,48]) hall(rectangle(78,22), 22, 27, .42);
    hall(rectangle(83,40), 22, 27, .51, true);
    for (const x of [-40,40]) {
        for (let z=-15; z<=15; z+=5) hall(circle(1.3,8), 0, 22, .58, true, x,z);
    }
    hall(circle(20), 27, 35, .45, true);
    hall(circle(16), 35, 55, .31);
    for (const [x,z] of circle(17,16)) hall(circle(1,8), 35, 55, .59, true, x,z);
    hall(circle(19), 55, 58, .55, true);
    for (let i=0; i<12; ++i) {
        const radius = 17.1 * Math.sqrt(1 - ((i+.5)/12)**2);
        hall(circle(radius), 58+i*2, 60+i*2, .09, true);
    }
    hall(circle(4.5), 82, 84, .56, true);
    hall(circle(3), 84, 90, .49);
    hall(circle(1.6), 90, 93.7, .23, true);

    const palace = building('Palace of Fine Arts', -122.44833, 37.80278, 22.5);
    for (const [x,z] of circle(20,8)) {
        palace(rectangle(7,7), 0, 6, .23, true, x,z);
        palace(circle(3.5,8), 6, 27, .1, true, x,z);
        palace(rectangle(8,8), 27, 30, .3, true, x,z);
    }
    palace(circle(24.4,24), 30, 34, .28, true);
    palace(circle(22,24), 34, 37, .12, true);
    for (let i=0; i<8; ++i) {
        const radius = 21.5 * Math.sqrt(1 - ((i+.5)/8)**2);
        palace(circle(radius,24), 37+1.55*i, 37+1.55*(i+1), .09, true);
    }

    // Three tapered legs with horizontal collars and separate antenna masts.
    const sutro = building('Sutro Tower', -122.45284, 37.75523, 30);
    const triangle = y => circle((y<150 ? 45.7 - 27.4*y/150 : 18.3 + 12.2*(y-150)/78.8)/Math.sqrt(3), 3);
    for (let i=0; i<40; ++i) {
        const y = i*5.72;
        for (const [x,z] of triangle(y+2.86))
            sutro(rectangle(3,3), y, y+5.72, Math.floor(i/4)%2 ? .48 : .01, true, x,z);
    }
    for (const y of [38,76,114,150,189,228.8]) sutro(triangle(y), y-3, y, .12, true);
    for (const [x,z] of triangle(228.8)) {
        for (let i=0; i<6; ++i) {
            const width = 3.3 - .42*i;
            sutro(rectangle(width,width), 228.8+11.5*i, 228.8+11.5*(i+1), i%2 ? .62 : .04, true, x,z);
        }
    }

    const fremont = building('181 Fremont', -122.39535, 37.78970, -37);
    for (let i=0; i<16; ++i) {
        const width = 38 - i*.7;
        fremont(rectangle(width,35), i*14, (i+1)*14, .86, false, i*.35);
    }
    fremont(rectangle(18,22), 224, 235, .91, true, 9);
    fremont(rectangle(2,2), 235, 246.9, .59, true, 17,-9);

    const california = building('555 California Street', -122.40377, 37.7921036, -10);
    california(rectangle(77,40), 0, 228, .015);
    for (let i=-3; i<=3; ++i) california(rectangle(10,39), 228, 237.4-Math.abs(i)*2.5, .018, true, i*10);
    const twin = building('345 California Center', -122.400463, 37.79260, 35);
    twin(rectangle(44,44), 0, 150, .58);
    for (const x of [-12,12]) {
        twin(rectangle(19,32), 150, 181, .64, false, x);
        twin(rectangle(8,14), 181, 190, .6, true, x);
        twin(rectangle(2,2), 190, 211.8, .5, true, x);
    }
    const round = building('101 California Street', -122.397956, 37.7928646);
    round(circle(27,24), 0, 165, .88);
    for (let i=0; i<4; ++i) round(circle(26-3*i,24), 165+i*4.5, 169.5+i*4.5, .85, false, -3*i);
    for (const [number,lon,lat,h] of [
        [1,-122.39962,37.794485,173.4], [2,-122.398478,37.794998,126],
        [3,-122.397368,37.795136,126], [4,-122.396198,37.795306,173.7],
    ]) {
        const center = building('Embarcadero Center '+number, lon, lat, -10);
        center(rectangle(68,46), 0, 14, .32);
        for (let i=-1; i<=1; ++i)
            center(rectangle(21,30), 14, h-9*Math.abs(i), .54, false, 20*i, 5*i);
    }
    for (const [name,lon,lat,h,w,d,angle,shade] of [
        ['Millennium Tower', -122.396187,37.79042,196.6,35,44,-37,.95],
        ['The Avery', -122.394564,37.787759,188.4,34,40,-37,.88],
        ['Park Tower', -122.394305,37.7903676,184.5,46,54,-37,.91],
        ['One Rincon Hill', -122.392162,37.785766,184.4,38,35,-37,.93],
        ['The Harrison', -122.392044,37.786417,165,36,34,-37,.86],
        ['575 Market Street', -122.40038,37.78957,174.7,52,34,-37,.18],
        ['44 Montgomery Street', -122.401877,37.789848,172.3,43,34,-10,.52],
        ['Spear Tower', -122.394531,37.793294,172,56,39,-37,.65],
        ['One Sansome Street', -122.401278,37.790422,168,42,43,-10,.92],
        ['First Market Tower', -122.39918,37.790521,161.2,44,39,-37,.5],
        ['One Front Street', -122.39884,37.791833,164,50,41,-10,.85],
        ['425 Market Street', -122.39816,37.791214,159.7,44,45,-37,.58],
        ['333 Bush Street', -122.40309,37.79061,150.9,46,41,-10,.46],
        ['Hilton Union Square', -122.410968,37.785399,150.3,59,29,-10,.41],
    ]) {
        const tower = building(name, lon, lat, angle);
        tower(rectangle(w,d), 0, h-7, shade);
        tower(rectangle(w*.78,d*.78), h-7, h, shade, true);
    }
}
