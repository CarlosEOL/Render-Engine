RaytracingAccelerationStructure scene : register(t0);
StructuredBuffer<float4> positions : register(t1); // xyz position, w liquid coverage or packed ship normal.

struct Material {
    float3 color;
    float reflectivity;
    uint firstVertex;
    float unitScale;
    uint kind;
    float diffusionMetres;
    float roughness;
    float metallic;
    uint finishFlags; // Bit 0 raster finish, bit 1 packed vertex normals.
};
StructuredBuffer<Material> materials : register(t2);
Texture2D<float4> rasterColor : register(t3);
Texture2D<float> rasterDepth : register(t4);
TextureCube<float4> skyRadiance : register(t5);
Texture2D<float4> waterNormal : register(t6);
SamplerState skySampler : register(s0);
RWTexture2D<float4> result : register(u0);
RWTexture2D<float4> reflectionSamples : register(u1);
RWTexture2D<float4> reflectionGuide : register(u2);

struct AreaLight {
    float4 positionRadius; // Negative radius tags onboard lights. Distances are metres.
    float4 normalRange;
    float4 radianceArea;
};

cbuffer View : register(b0) {
    column_major float4x4 projection;
    column_major float4x4 inverseProjection;
    float4 eyeScale;      // Camera position in projection units and metres per unit
    float4 lightRange;
    float4 submergedSunDepth; // Refracted direction to the Sun and camera depth in metres
    uint4 region;        // Left, top, width, height
    uint4 options;       // Depth/sky/ship light flags, underwater, reflection, refraction
    float4 sky;          // Local zenith and atmospheric contribution
    uint4 lighting;      // Area emitter count, weather flash, dry pack ice, visor range (m)
    AreaLight emitters[12];
    AreaLight weatherLight;
};
cbuffer Pass : register(b1) { uint passIndex; };

static const uint Primary = 1;
static const uint Reflective = 2;
static const uint Transmitted = 4;
static const uint Shadow = 8;
static const uint Indirect = 16;
static const uint Surface = 1;
static const uint Bottom = 2;
static const uint Solid = 3;
static const uint Submerged = 4;
static const uint Glass = 5;
static const uint Helmet = 6;

struct Hit {
    float distance;
    uint geometry;
    uint primitive;
    float2 bary;
};

Hit Trace(float3 origin, float3 direction, float limit, uint channel, float minimum = .015) {
    RayDesc ray;
    ray.Origin = origin;
    ray.Direction = direction;
    ray.TMin = minimum;
    ray.TMax = max(minimum,limit);
    RayQuery<RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> query;
    const uint flags = channel == Primary ? RAY_FLAG_FORCE_OPAQUE :
        channel == Shadow ? RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH : 0;
    query.TraceRayInline(scene, flags, channel, ray);
    while (query.Proceed()) {
        const uint geometry = query.CandidateInstanceID() + query.CandidateGeometryIndex();
        const Material material = materials[geometry];
        const uint vertex = material.firstVertex + query.CandidatePrimitiveIndex() * 3;
        const float2 uv = query.CandidateTriangleBarycentrics();
        const float liquid = dot(float3(positions[vertex].w,positions[vertex+1].w,positions[vertex+2].w),
                                 float3(1-uv.x-uv.y,uv));
        // The top of a wet triangle is transparent to secondary rays. The
        // hidden bottom mesh only represents the seabed on its wet side.
        if (material.kind == Bottom ? liquid >= .5 : liquid < .5)
            query.CommitNonOpaqueTriangleHit();
    }
    Hit hit;
    hit.distance = -1;
    hit.geometry = hit.primitive = 0;
    hit.bary = 0;
    if (query.CommittedStatus() == COMMITTED_TRIANGLE_HIT) {
        hit.distance = query.CommittedRayT();
        hit.geometry = query.CommittedInstanceID() + query.CommittedGeometryIndex();
        hit.primitive = query.CommittedPrimitiveIndex();
        hit.bary = query.CommittedTriangleBarycentrics();
    }
    return hit;
}

float3 FaceNormal(Hit hit, float3 incident) {
    const uint offset = materials[hit.geometry].firstVertex + hit.primitive * 3;
    const float scale = materials[hit.geometry].unitScale;
    float3 n = normalize(cross((positions[offset + 1].xyz - positions[offset].xyz) * scale,
                               (positions[offset + 2].xyz - positions[offset].xyz) * scale));
    return dot(n, incident) > 0 ? -n : n;
}

// Inverse of packShipNormal. Decode before interpolation so the octahedral
// fold cannot produce a seam as a curved chine turns away from the bow.
float3 ShipVertexNormal(float encoded) {
    const uint bits = (uint)encoded;
    const float2 uv = float2(bits & 4095u, bits >> 12) * (2.0 / 4095.0) - 1;
    float3 n = float3(uv, 1 - abs(uv.x) - abs(uv.y));
    if (n.z < 0) n.xy = (1 - abs(uv.yx)) * (2 * step(0.0, uv) - 1);
    return normalize(n);
}

float3 ShadingNormal(Hit hit, float3 face) {
    const Material material = materials[hit.geometry];
    if ((material.finishFlags & 2u) == 0) return face;
    const uint i = material.firstVertex + hit.primitive * 3;
    const float3 n = ShipVertexNormal(positions[i].w) * (1 - hit.bary.x - hit.bary.y)
                   + ShipVertexNormal(positions[i+1].w) * hit.bary.x
                   + ShipVertexNormal(positions[i+2].w) * hit.bary.y;
    if (dot(n,n) < 1e-8) return face;
    return normalize(dot(n,face) < 0 ? -n : n);
}

float3 Normal(Hit hit, float3 incident) {
    return ShadingNormal(hit, FaceNormal(hit, incident));
}

float4 Project(float3 location) {
    return mul(projection, float4(eyeScale.xyz + location / eyeScale.w, 1));
}

float RasterDistance(float depth, float3 direction) {
    if ((options.x & 1) != 0)
        return (exp2(depth * log2(1 + 20000.0 * 1e12)) - 1) * .1495978707;
    const float4 start = mul(projection, float4(eyeScale.xyz,1));
    const float4 step = mul(projection, float4(direction / eyeScale.w,0));
    const float z = depth * 2 - 1;
    return (z * start.w - start.z) / (step.z - z * step.w);
}

bool Lookup(float4 clip, out uint2 pixel) {
    // The shared scene flips clip-space Y before rasterization so the native
    // render target is addressed in the engine's bottom-up texture order.
    float2 uv = clip.xy / max(clip.w, 1e-22) * .5 + .5;
    pixel = region.xy + min(uint2(saturate(uv) * region.zw), region.zw - 1);
    return clip.w > 0 && all(uv >= 0) && all(uv < 1);
}

float3 Environment(float3 direction) {
    if ((options.x & 2) != 0) return skyRadiance.SampleLevel(skySampler,direction,0).rgb;
    const float3 ambient = float3(.005,.009,.015);
    if (sky.w <= 0) return ambient;
    const float elevation = dot(direction,sky.xyz);
    const float sunHeight = dot(lightRange.xyz,sky.xyz);
    const float daytime = smoothstep(-.14,.24,sunHeight);
    const float towardsLight = pow(saturate(dot(direction,lightRange.xyz)),9);
    const float twilight = smoothstep(-.19,-.03,sunHeight)*(1-daytime);
    const float3 horizon = float3(.12,.19,.28)*daytime + float3(.22,.082,.027)*twilight*towardsLight;
    const float3 zenith = float3(.024,.082,.20)*daytime;
    const float3 air = lerp(horizon,zenith,sqrt(saturate(elevation)))
        + float3(.18,.148,.10)*daytime*towardsLight;
    return ambient+air*sky.w*smoothstep(-.028,.024,elevation);
}

float3 WaterEnvironment(float3 direction) {
    // A missed ray below the local tangent sees the horizon through the
    // water's surface roughness. Sample the sky side of the horizon.
    if (sky.w > 0) {
        const float elevation = dot(direction,sky.xyz);
        // Keep the cube's bilinear footprint above its sky/ground boundary.
        // A soft lower bound avoids building a hard line into the reflection.
        const float floor = .009;
        if ((options.x & 4) != 0 && elevation < .20) {
            // Unresolved wave slopes spread the grazing reflection over a
            // lobe. Average its visible part instead of redirecting every
            // below-horizon sample into the same narrow sky stripe.
            const float center = max(elevation, floor);
            const float grazing = 1 - smoothstep(.025, .20, center);
            const float spread = .036 * grazing;
            const float low = max(floor, center - spread);
            const float high = center + spread;
            const float3 steps = lerp(low, high, float3(1.0 / 6, .5, 5.0 / 6)) - elevation;
            const float3 reflected = .25 * Environment(normalize(direction + sky.xyz * steps.x))
                                   + .50 * Environment(normalize(direction + sky.xyz * steps.y))
                                   + .25 * Environment(normalize(direction + sky.xyz * steps.z));
            // Sea mist diffuses the strongest color in grazing reflections.
            // Preserve their luminance and leave the neutral sky reflections alone.
            const float luminance = dot(reflected, float3(.2126, .7152, .0722));
            const float warmth = (reflected.r - reflected.b) / max(reflected.r, .001);
            const float veil = .68 * grazing * smoothstep(.24, .89, warmth);
            return lerp(reflected, luminance.xxx, veil);
        }
        const float lift = .5 * ((floor-elevation) + sqrt((floor-elevation)*(floor-elevation) + .000012));
        direction = normalize(direction + sky.xyz * lift);
    }
    return Environment(direction);
}

// Match SurfaceMaterial.h when a ray cannot reuse a shaded raster pixel.
// The acceleration structure stores one representative finish per draw.
float3 DirectResponse(float3 base, float roughness, float metallic, float f0,
                      float3 n, float3 v, float3 l) {
    const float nl = saturate(dot(n,l));
    const float nv = saturate(dot(n,v));
    if (nl<=0 || nv<=0) return 0;
    const float3 h = (v+l)*rsqrt(max(1e-8,dot(v+l,v+l)));
    const float nh = saturate(dot(n,h));
    const float r = clamp(roughness,.115,1);
    const float a2 = r*r*r*r;
    const float d = (1-nh*nh)+nh*nh*a2;
    const float mask = nl*sqrt(nv*nv*(1-a2)+a2)+nv*sqrt(nl*nl*(1-a2)+a2);
    const float3 albedo = saturate(base);
    const float3 normalF = lerp(f0.xxx,albedo,metallic);
    const float3 F = normalF+(1-normalF)*pow(1-saturate(dot(v,h)),5);
    return nl*((1-F)*(1-metallic)*albedo+F*(.5*a2/(d*d*max(mask,1e-6))));
}

// The acceleration structure stores a single finish for an entire draw.
// Approximate a small luminous core only when the ray actually hits a
// fixture-sized patch behind the light, never the full area of its spill.
float FixtureCoverage(AreaLight light,float3 delta,float3 normal) {
    const float radius=clamp(abs(light.positionRadius.w),.025,.16);
    const float3 axis=light.normalRange.xyz;
    const bool directed=dot(axis,axis)>.1;
    if(directed && dot(axis,normal)<.65)return 0;
    const float depth=dot(delta,directed?axis:normal);
    if(depth<-.005 || depth>.15)return 0;
    const float radialSq=max(0,dot(delta,delta)-depth*depth);
    return 1-smoothstep(.25*radius*radius,radius*radius,radialSq);
}

// Reuse a cosine-weighted path's first hit for next-event estimation.
// Reflection and transmission only need fixture emission, so their calls
// specialize away the light selection and the extra visibility ray.
float3 ShipRadiance(Material material,float3 location,float3 normal,bool diffuse) {
    if((options.x&8)==0 || options.y!=0)return 0;
    const bool fixture=material.kind==Solid || material.kind==Glass;
    if(!diffuse && !fixture)return 0;
    float3 emission=0, bestFlux=0, bestDelta=0;
    float bestScore=0;
    [loop] for(uint i=0;i<lighting.x;++i){
        const AreaLight light=emitters[i];
        if(light.positionRadius.w>=0)continue;
        const float3 delta=light.positionRadius.xyz-location;
        const float d2=dot(delta,delta);
        // Direct lamp emission is already integrated by EmissiveBounce
        // on the diffuse receiver. Sampling it again would double-count
        // that path and cause isolated bright pixels on dark cabin walls.
        if(!diffuse && d2<.05)
            emission=max(emission,light.radianceArea.rgb*FixtureCoverage(light,delta,normal));
        const float range=light.normalRange.w;
        if(!diffuse || d2<.0025 || d2>=range*range)continue;
        const float invDistance=rsqrt(d2);
        const float3 toward=delta*invDistance;
        const float3 axis=light.normalRange.xyz;
        const float facing=dot(axis,axis)>.1?saturate(-dot(axis,toward)):1;
        const float cosine=saturate(dot(normal,toward))*facing;
        if(cosine<.002)continue;
        const float fade=1-smoothstep(.65*range,range,d2*invDistance);
        const float radius=abs(light.positionRadius.w);
        const float solidAngle=saturate(.318309886*light.radianceArea.w/(d2+radius*radius));
        const float3 flux=light.radianceArea.rgb*(cosine*fade*solidAngle);
        const float score=dot(flux,float3(.2126,.7152,.0722));
        if(score>bestScore){
            bestScore=score;
            bestFlux=flux;
            bestDelta=delta;
        }
    }
    if(!diffuse || bestScore<.0001 || material.metallic>=1)return emission;
    // Work entirely in camera-relative metres, including offscreen hits.
    // Stop before the lens and bias only millimetres off the bounce surface.
    const float3 bias=normal*.006;
    const float3 ray=bestDelta-bias;
    const float distance=length(ray);
    if(Trace(location+bias,ray/distance,distance-.015,Shadow,.003).distance>=0)return emission;
    return emission+bestFlux*saturate(material.color)*(1-material.metallic);
}

float3 Radiance(Hit hit, float3 origin, float3 direction) {
    const Material material = materials[hit.geometry];
    const float3 location = origin + direction * hit.distance;
    const float4 clip = Project(location);
    const float3 n = Normal(hit, direction);
    const float3 approximate = ShipRadiance(material,location,n,false) +
        .14*material.color + .80*DirectResponse(material.color,
        material.roughness,material.metallic,material.kind==Bottom?.004:.04,n,-direction,lightRange.xyz);
    uint2 pixel;
    // The bottom is absent from the above-water raster. Its projected depth
    // can round to the same value as a different surface at long distances.
    if (material.kind != Bottom && Lookup(clip, pixel)) {
        const float4 sampleColor = rasterColor[pixel];
        if (sampleColor.a < .049 || sampleColor.a > .405) {
            const float range = length(location);
            const float error = abs(RasterDistance(rasterDepth[pixel],location/max(.001,range))-range);
            const float agreement = 1-smoothstep(max(.025,range*.000035),max(.10,range*.00015),error);
            const float2 uv = clip.xy/clip.w*.5+.5;
            const float2 edge = min(uv,1-uv);
            return lerp(approximate,sampleColor.rgb,agreement*smoothstep(0,.055,min(edge.x,edge.y)));
        }
    }
    return approximate;
}

// The visor is small and highly curved. Trace one ray per reflective
// pixel so the checkerboard filter cannot borrow from the metal rim.
float3 VisorReflection(float3 base, float3 location, float3 direction, float4 coating, float distance) {
    const float limit = min(lightRange.w, float(lighting.w));
    if (options.z == 0 || distance >= limit || coating.w > -.03) return base;
    const float3 normal = normalize(coating.xyz);
    const float3 reflected = reflect(direction, normal);
    const float3 start = location + normal * .002;
    const Hit mirror = Trace(start, reflected, limit, Reflective, .002);
    float weight = -coating.w * (1-smoothstep(.8*limit,limit,distance));
    float3 incoming;
    if (mirror.distance >= 0) {
        incoming = Radiance(mirror,start,reflected);
        weight *= 1-smoothstep(.8*limit,limit,mirror.distance);
    } else if ((options.x & 2) != 0) {
        incoming = Environment(reflected);
    } else {
        return base;
    }
    const float3 gold = lerp(float3(1,.69,.34),1.0.xxx,pow(1-saturate(dot(normal,-direction)),4));
    // Preserve high-intensity solar and flashlight glints from the coating.
    return lerp(base, incoming*gold + max(base-1,0),weight);
}

// Reverse two short transport paths from a point beneath the receiver.
// A path must exit the same terrain mesh and see the light at its entry
// point. Never borrow radiance from a rock, water, or an unrelated mesh.
float3 DiffuseTerrain(Hit surface, float3 location, float3 n, float3 alit, float3 shaded, float radius) {
    const float3 sun=lightRange.xyz;
    const float mu=dot(n,sun);
    const float nearWeight=1-smoothstep(radius*170,radius*350,surface.distance);
    if (nearWeight<=0 || mu<=.035 || max(alit.x,max(alit.y,alit.z))<.003) return shaded;
    const float3 projected=sun-n*mu;
    const float3 axis=normalize(dot(projected,projected)>.001 ? projected :
        cross(n,abs(n.y)<.95?float3(0,1,0):float3(1,0,0)));
    const float3 inside=location-n*(radius*.6);
    const float ice=smoothstep(.045,.16,radius);
    const float3 absorption=lerp(float3(.78,1.15,1.55),float3(1.32,.88,.66),ice);
    float3 scattered=0;
    [unroll] for(int i=0;i<2;++i){
        const float3 ray=n*.6+axis*(i==0?.8:-.8);
        const Hit entry=Trace(inside,ray,2.5*radius,Indirect,radius*.02);
        if(entry.distance<=0 || entry.geometry!=surface.geometry)continue;
        const float3 entryNormal=-Normal(entry,ray);
        const float alignment=smoothstep(.45,.95,dot(entryNormal,n));
        if(alignment<=0)continue;
        const float3 entryPoint=inside+ray*entry.distance;
        const float incidence=saturate(dot(entryNormal,sun));
        const float bias=max(.0004,.025*radius);
        float3 incoming=alit*clamp(incidence/mu,0,1.75);
        if(incidence<=.035 || Trace(entryPoint+entryNormal*bias,sun,lightRange.w,Shadow,bias).distance>=0)
            incoming*=.38;
        const float3 weight=exp(-absorption*(entry.distance/radius))*alignment;
        scattered+=(incoming-shaded)*weight;
    }
    return shaded+scattered*(nearWeight*lerp(.055,.42,ice));
}

float Occlusion(Hit hit,float radius){
    return hit.distance<0?0:1-smoothstep(0,radius,hit.distance);
}

// A diffuse hit represents a solid angle, not a mirror sample. Use the
// diffuse part of the hit material rather than reprojecting a camera pixel
// (including its visor highlights, suit markings and view-dependent light).
float3 DiffuseRadiance(Hit hit, float3 normal, float3 sun) {
    const Material m = materials[hit.geometry];
    const float incidence = saturate(dot(normal,sun));
    return saturate(m.color)*(1-m.metallic)*(.14+.80*incidence);
}

// Rotate the hemisphere quadrature across pixels. Fixed world-space rays
// project a complete duplicate of each occluder along every sample axis.
// The pattern is deterministic, including when the simulation is paused.
void DiffuseBasis(uint2 pixel,float3 n,out float3 first,out float3 second,out float3 across){
    const float3 t=normalize(cross(abs(n.y)<.96?float3(0,1,0):float3(1,0,0),n));
    const float3 b=cross(n,t);
    const float phase=frac(52.9829189*frac(dot(float2(pixel),float2(.06711056,.00583715))));
    float sine,cosine;
    sincos(6.2831853*phase,sine,cosine);
    const float3 axis=t*cosine+b*sine;
    across=b*cosine-t*sine;
    const float u=frac(dot(float2(pixel),float2(.75487767,.56984029)));
    // Opposing strata of the cosine-weighted hemisphere (sin^2 theta).
    const float r=.04+.46*u;
    first=n*sqrt(1-r)+axis*sqrt(r);
    second=n*sqrt(r)-axis*sqrt(1-r);
}

// Local contact shading for opaque objects. The diffuse bounce originates
// centimetres away to avoid terrain acne. Start these rays much closer so
// recessed panels, suit seams and the gap under a boot can occlude the sky.
float ObjectOcclusion(float3 location,float3 normal,float range){
    const float fade=1-smoothstep(32.0,72.0,range);
    if(fade<=0)return 0;
    const float3 tangent=normalize(cross(abs(normal.y)<.96?float3(0,1,0):float3(1,0,0),normal));
    const float3 bitangent=cross(normal,tangent);
    const float bias=max(.0015,range*.00012);
    const float3 origin=location+normal*bias;
    const float radius=clamp(.20*range,.38,1.65);
    // Opposed pairs keep a flat plane unoccluded. The same directions on
    // successive frames keep small moving objects free of temporal noise.
    float blocked=0;
    const int pairs=3;
    [loop] for(int i=0;i<pairs;++i){
        const float3 axis=i==0?tangent:i==1?bitangent:(tangent+bitangent)*.70710678;
        const float elevation=i==2?.98:.53;
        [unroll] for(int side=-1;side<=1;side+=2){
            const float3 ray=normalize(normal*elevation+axis*side);
            const Hit h=Trace(origin,ray,radius,Indirect,bias*.5);
            blocked+=.68*Occlusion(h,radius)+.32*Occlusion(h,.18);
        }
    }
    return fade*blocked/(2*pairs);
}

float3 ShadeAmbient(float3 base,float occlusion,float direct){
    return base-min(base,.28)*occlusion*lerp(.60,.23,saturate(direct));
}

float3 ViewDirection(uint2 pixelInRegion) {
    const float2 ndc = (float2(pixelInRegion) + .5) / float2(region.zw) * 2 - 1;
    const float4 h = mul(inverseProjection, float4(ndc, .5, 1));
    return normalize(h.xyz-eyeScale.xyz*h.w);
}

float3 RasterPosition(uint2 pixelInRegion) {
    const float3 direction = ViewDirection(pixelInRegion);
    return direction * RasterDistance(rasterDepth[region.xy + pixelInRegion], direction);
}

float3 ReceiverNormal(uint2 pixel, float3 location, float3 direction) {
    // Foliage and other raster-only receivers can still be lit. Prefer the
    // neighbor on the same surface when an edge has a depth discontinuity.
    const uint2 lo = max(pixel, uint2(1,1)) - 1;
    const uint2 hi = min(pixel + 1, region.zw - 1);
    const float3 left = location - RasterPosition(uint2(lo.x,pixel.y));
    const float3 right = RasterPosition(uint2(hi.x,pixel.y)) - location;
    const float3 down = location - RasterPosition(uint2(pixel.x,lo.y));
    const float3 up = RasterPosition(uint2(pixel.x,hi.y)) - location;
    const float3 du = lo.x!=pixel.x && (hi.x==pixel.x || dot(left,left)<dot(right,right)) ? left : right;
    const float3 dv = lo.y!=pixel.y && (hi.y==pixel.y || dot(down,down)<dot(up,up)) ? down : up;
    const float3 crossNormal = cross(du,dv);
    const float lengthSquared = dot(crossNormal,crossNormal);
    if(lengthSquared <= 1e-12 || !isfinite(lengthSquared)) return -direction;
    return crossNormal * (dot(crossNormal,direction)>0 ? -rsqrt(lengthSquared) : rsqrt(lengthSquared));
}

float3 WaterTransmission(float distance) {
    return exp(-max(0,distance) * float3(.155,.057,.034));
}

float WetRayLength(float depth, float3 direction, float limit) {
    const float elevation = dot(direction,sky.xyz);
    return elevation > .001 ? min(limit,depth/elevation) : limit;
}

// A fixed disc pattern softens distant blockers without temporal noise.
// Keep the centre ray to retain thin contact shadows.
float SunOcclusion(float3 start,float3 sun,float distanceLimit){
    const float3 u=normalize(cross(abs(sun.y)<.95 ? float3(0,1,0) : float3(1,0,0),sun));
    const float3 v=cross(sun,u);
    float blocked=Trace(start,sun,distanceLimit,Shadow).distance>=0 ? 1.0 : 0.0;
    [loop] for(int i=0;i<4;++i){
        const float3 axis=i<2 ? u : v;
        const float3 ray=normalize(sun+axis*((i&1) ? .0036 : -.0036));
        blocked+=Trace(start,ray,distanceLimit,Shadow).distance>=0 ? 1.0 : 0.0;
    }
    return blocked*.2;
}

float SubmergedSunVisibility(float3 start, float depth, float3 sun) {
    const float3 across = normalize(cross(abs(sun.y)<.95 ? float3(0,1,0) : float3(1,0,0),sun));
    float visible = 0;
    // Sample either side of the refracted light direction. A little angular
    // spread from the water smooths thin frond shadows without frame noise.
    [loop] for (int i=0; i<4; ++i) {
        const float3 axis=i<2 ? across : cross(sun,across);
        const float3 ray = normalize(sun + axis*((i&1) ? .012 : -.012));
        const float distance = WetRayLength(depth,ray,75.0);
        visible += Trace(start,ray,distance,Shadow,.004).distance < 0 ? .25 : 0;
    }
    return visible;
}

float3 SubmergedLighting(uint2 pixel,float3 base, Hit surface, float3 location, float3 normal) {
    const bool animal=materials[surface.geometry].kind==Submerged;
    if(animal)base=ShadeAmbient(base,ObjectOcclusion(location,normal,surface.distance),
                                dot(normal,submergedSunDepth.xyz));
    const float receiverDepth = submergedSunDepth.w - dot(location,sky.xyz);
    const float day = smoothstep(-.035,.22,dot(sky.xyz,lightRange.xyz));
    const float strength = day * smoothstep(0,.18,receiverDepth)
        * (1-smoothstep(38.0,65.0,receiverDepth)) * (1-smoothstep(34.0,60.0,surface.distance));
    if (strength < .001) return base;

    const float3 sun = submergedSunDepth.xyz;
    const float3 start = location + normal * .014;
    const float startDepth = max(.004,receiverDepth - .014*dot(normal,sky.xyz));
    const float incidence = saturate(dot(normal,sun));
    if (incidence > .025) {
        const float visibility = SubmergedSunVisibility(start,startDepth,sun);
        base *= 1 - strength * (1-visibility) * (.72 * smoothstep(.025,.72,incidence));
    }

    float3 first,second,across;
    DiffuseBasis(pixel,normal,first,second,across);
    float enclosed = 0;
    float3 indirect = 0;
    [unroll] for (int sampleIndex=0; sampleIndex<2; ++sampleIndex) {
        const float3 ray = sampleIndex==0 ? first : second;
        const Hit hit = Trace(start,ray,WetRayLength(startDepth,ray,12.0),Indirect,.004);
        if (hit.distance < 0) continue;
        enclosed += .5*(1-smoothstep(.05,2.0,hit.distance));
        indirect += DiffuseRadiance(hit,Normal(hit,ray),sun) * WaterTransmission(hit.distance)
            * (.5*(1-smoothstep(8.0,12.0,hit.distance)));
    }
    const Material receiver = materials[surface.geometry];
    const float3 albedo = receiver.kind==Surface ? float3(.40,.35,.25) : receiver.color;
    return base * (animal?1:1-.29*enclosed*strength) + albedo * indirect * (.16*strength);
}

float3 EmissiveBounce(uint2 pixel, float3 location, float3 direction, float3 surfaceNormal, bool hasSurfaceNormal,
                      float3 albedo, float roughness, float metallic, float f0) {
    float3 incoming = 0;
    [loop] for (uint i=0;i<lighting.x+lighting.y;++i) {
        AreaLight light = weatherLight;
        if(i<lighting.x)light=emitters[i];
        const float3 delta = light.positionRadius.xyz-location;
        const float squaredDistance = dot(delta,delta);
        const float range = light.normalRange.w;
        if(squaredDistance >= range*range || squaredDistance < .0025) continue;
        if(!hasSurfaceNormal){
            surfaceNormal = ReceiverNormal(pixel,location,direction);
            hasSurfaceNormal = true;
        }
        const float distance = sqrt(squaredDistance);
        const float3 towardLight = delta/distance;
        const float receiverCosine = saturate(dot(surfaceNormal,towardLight));
        const float3 emitterNormal = light.normalRange.xyz;
        const float emitterCosine = dot(emitterNormal,emitterNormal)>.1 ? saturate(-dot(emitterNormal,towardLight)) : 1;
        const float weight = receiverCosine * emitterCosine;
        if(weight < .002) continue;
        const float3 start = location+surfaceNormal*.045;
        const float3 shadowRay = light.positionRadius.xyz-start;
        const float shadowDistance = length(shadowRay);
        if(shadowDistance>.05){
            if(Trace(start,shadowRay/shadowDistance,shadowDistance-.025,Shadow).distance >= 0) continue;
        }
        const float fade = 1-smoothstep(.65*range,range,distance);
        const float sourceSize = abs(light.positionRadius.w);
        float3 response=DirectResponse(albedo,roughness,metallic,f0,surfaceNormal,-direction,towardLight);
        incoming += light.radianceArea.rgb * light.radianceArea.w * response *
            (fade*emitterCosine/(squaredDistance+sourceSize*sourceSize));
    }
    return incoming * .318309886;
}

// Terrain has no sharp reflection, so its existing scratch texels can hold
// diffuse light and occlusion. Keep the direct shadow and albedo unfiltered.
static const float diffuseGuide = 2.0;
float3 ResolveGround(uint2 pixel,float3 normal,float3 base) {
    const float depth=rasterDepth[pixel];
    float4 sum=reflectionSamples[pixel]*2;
    float weights=2;
    [unroll] for(int y=-1;y<=1;++y){
        [unroll] for(int x=-1;x<=1;++x){
            if(x==0 && y==0)continue;
            const int2 p=int2(pixel)+int2(x,y);
            if(any(p<int2(region.xy)) || any(p>=int2(region.xy+region.zw)))continue;
            const float4 guide=reflectionGuide[p];
            if(guide.w!=diffuseGuide)continue;
            const float align=saturate(dot(normal,guide.xyz));
            const float weight=align*align*align*align*(1-smoothstep(.00015,.0016,abs(rasterDepth[p]-depth)));
            sum+=weight*reflectionSamples[p];
            weights+=weight;
        }
    }
    const float4 diffuse=sum/weights;
    return base*(1-diffuse.a)+diffuse.rgb;
}

float3 ReconstructReflection(uint2 pixel, float3 normal, bool water) {
    const float4 center = reflectionSamples[pixel];
    if (center.a >= 0 || (!water && center.a >= -1)) return center.rgb;
    const float3 direction = reflect(ViewDirection(pixel-region.xy),normal);
    const float3 fallback = water ? WaterEnvironment(direction) : Environment(direction);
    if (center.a == -1) return fallback;
    const float depth = rasterDepth[pixel];
    const float wet = water ? waterNormal[pixel].a : 0;
    float4 combined = 0;
    float referenceHit = -2;
    [unroll] for (int y = -1; y <= 1; ++y) {
        [unroll] for (int x = -1; x <= 1; ++x) {
            if (abs(x)+abs(y) != 1) continue;
            const int2 neighbor = int2(pixel) + int2(x,y);
            if (any(neighbor < int2(region.xy)) || any(neighbor >= int2(region.xy + region.zw))) continue;
            const float4 candidate = reflectionSamples[neighbor];
            const float4 guide = reflectionGuide[neighbor];
            const float wetDifference = water ? abs(wet-waterNormal[neighbor].a) : 0;
            if (candidate.a < -1 || guide.a==diffuseGuide || (water ? guide.a >= 0 : guide.a <= 0) ||
                wetDifference > .3 || abs(rasterDepth[neighbor]-depth) > .0016 || dot(guide.xyz,normal) < .88) continue;
            if (!water) {
                if (referenceHit < -1) referenceHit = candidate.a;
                if ((candidate.a < 0) != (referenceHit < 0)) continue;
            }
            const float weight = exp(-abs(rasterDepth[neighbor]-depth)*2400)
                * pow(saturate(dot(guide.xyz,normal)),16)
                * (1-smoothstep(.06,.30,wetDifference))
                * (water || candidate.a < 0 ? 1 : exp(-abs(candidate.a-referenceHit)/max(2.0,referenceHit*.15)));
            combined += float4(water && candidate.a < 0 ? fallback : candidate.rgb,1) * weight;
        }
    }
    if (combined.a > .0001) return combined.rgb/combined.a;
    return fallback;
}

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID) {
    if (any(id.xy >= region.zw)) return;
    const uint2 pixel = region.xy + id.xy;
    if (passIndex != 0) {
        const float4 guide = reflectionGuide[pixel];
        if (guide.a != 0) {
            const float4 base = result[pixel];
            if(guide.a==diffuseGuide)result[pixel]=float4(ResolveGround(pixel,guide.xyz,base.rgb),base.a);
            else result[pixel] = float4(lerp(base.rgb, ReconstructReflection(pixel,guide.xyz,guide.a<0),abs(guide.a)),base.a);
        }
        return;
    }
    reflectionSamples[pixel] = float4(0,0,0,-2);
    reflectionGuide[pixel] = 0;
    const float4 original = rasterColor[pixel];
    float3 color = original.rgb;
    const float rasterZ = rasterDepth[pixel];
    if (rasterZ < .99999) {
        const float3 direction = ViewDirection(id.xy);
        const bool waterTag = original.a >= .049 && original.a <= .405;
        const bool puddle = original.a < -.001;
        const float4 wave = waterTag || puddle ? waterNormal[pixel] : 0;
        const bool rasterWater = wave.a > 0;
        const float rasterRange = RasterDistance(rasterZ,direction);
        // Underwater, a centimetre-scale mismatch can move a shadow from a
        // foreground frond onto the seabed at its silhouette.
        const float primarySlack = options.y != 0
            ? max(.018,abs(rasterRange)*.00014) : max(.08,abs(rasterRange)*.00017);
        Hit surface;
        surface.distance = -1;
        surface.geometry = surface.primitive = 0;
        surface.bary = 0;
        if (rasterWater) {
            // The raster pass already resolved the wave and its exact wet
            // coverage. Avoid selecting a second surface at the shoreline.
            surface.distance = rasterRange;
        } else if (rasterRange > .015 && rasterRange < lightRange.w + primarySlack) {
            surface = Trace(0, direction, min(lightRange.w,rasterRange+primarySlack), Primary,
                options.y != 0 ? .004 : .015);
        }
        if (options.y != 0) {
            if (surface.distance >= 0) {
                const float match = 1-smoothstep(primarySlack*.25,primarySlack,abs(rasterRange-surface.distance));
                if (match > 0) {
                    const float3 location = direction * surface.distance;
                    color = lerp(color,SubmergedLighting(pixel,color,surface,location,Normal(surface,direction)),match);
                }
            }
            result[pixel] = float4(clamp(color,0,65000),original.a);
            return;
        }
        Material receiver=materials[surface.geometry];
        bool hasFinish=false;
        if (surface.distance >= 0) {
            const float3 location = direction * surface.distance;
            const float depthError = abs(rasterRange-surface.distance);
            const float agreement = rasterWater ? 1 : 1-smoothstep(primarySlack*.25,primarySlack,depthError);
            const float geometryInfluence = 1 - smoothstep(lightRange.w*.8,lightRange.w,surface.distance);
            const float influence = agreement * (rasterWater ? 1 : geometryInfluence);
            if (influence > 0) {
                if(!rasterWater && (receiver.finishFlags & 1u)!=0){
                    // Keep luminous faces out of solar shadows. Decode the
                    // matte or metal finish only for matching primary hits.
                    const float4 finish=waterNormal[pixel];
                    if(finish.w< -5.5){result[pixel]=original;return;}
                    if(finish.w<= -2){
                        hasFinish=true;
                        receiver.color=saturate(finish.rgb);
                        receiver.metallic=finish.w<=-4 ? 1 : 0;
                        receiver.roughness=saturate(-finish.w-2-2*receiver.metallic);
                        receiver.reflectivity=lerp(.04,dot(receiver.color,float3(.2126,.7152,.0722)),receiver.metallic);
                    }
                }
                const Material material = receiver;
                if (!rasterWater && material.kind == Helmet) {
                    const float4 coating = waterNormal[pixel];
                    if (coating.w < 0) {
                        const float3 mirror = VisorReflection(color,location,direction,coating,surface.distance);
                        result[pixel] = float4(clamp(lerp(color,mirror,influence),0,65000),original.a);
                        return;
                    }
                }
                const bool water = rasterWater || (material.kind == Surface && waterTag);
                const bool glass = !water && material.kind == Glass;
                const float3 geometryNormal = rasterWater ?
                    (sky.w > 0 ? sky.xyz : normalize(wave.xyz)) : FaceNormal(surface, direction);
                const float waterCoverage = rasterWater ? saturate(wave.a) :
                    water && original.a < .099 ? saturate((original.a - .05) / .048) : 1;
                // Keep the wave normal continuous at grazing angles. A hard
                // switch to triangle normals is visible as whole mesh facets.
                const float3 shadingNormal = rasterWater ? normalize(wave.xyz) : ShadingNormal(surface,geometryNormal);
                const float3 normal = normalize(shadingNormal-direction*max(.002+dot(shadingNormal,direction),0));
                const float offset = max(.025, surface.distance * .000015);
                const float3 exterior = location + geometryNormal * offset;
                const float3 interior = location - geometryNormal * offset;
                if (!glass && geometryInfluence > 0 && dot(normal, lightRange.xyz) > .035) {
                    const float blocked=SunOcclusion(exterior,lightRange.xyz,lightRange.w);
                    const float shadow = water ? smoothstep(.035,.10,dot(geometryNormal,lightRange.xyz)) : 1;
                    color *= 1 - .62*blocked*shadow*geometryInfluence*(water ? waterCoverage : 1);
                }
                if (!water && material.kind==Surface && material.diffusionMetres>0) {
                    // Bright, near-neutral snow on mixed Earth terrain has a
                    // longer transport length than the surrounding dry soil.
                    float radius=material.diffusionMetres;
                    if(radius>.02 && radius<.045)
                        radius=lerp(radius,.14,smoothstep(.22,.55,min(original.r,min(original.g,original.b))));
                    color=DiffuseTerrain(surface,location,geometryNormal,original.rgb,color,radius);
                }
                const bool openIce=lighting.z!=0 && material.kind==Surface;
                const float aoWeight=1-smoothstep(12.0,32.0,surface.distance);
                if (!water && !glass && (!openIce || aoWeight>0)) {
                    float3 first,second,across;
                    DiffuseBasis(pixel,normal,first,second,across);
                    const float aoRadius=2.4;
                    const float bounceRange = openIce ? aoRadius : (options.x & 1) != 0 ? min(lightRange.w, 160.0) : lightRange.w;
                    const Hit a = Trace(exterior, first, bounceRange, Indirect);
                    const Hit b = Trace(exterior, second, bounceRange, Indirect);
                    // Reuse the nearest diffuse hits and fill in the two
                    // grazing quadrants. No screen-space depth sampling.
                    float attenuation=0;
                    if(material.kind==Solid || material.kind==Submerged){
                        color=ShadeAmbient(color,ObjectOcclusion(location,normal,surface.distance),
                                           dot(normal,lightRange.xyz));
                    }else if (aoWeight>0) {
                        float ao=.5*(Occlusion(a,aoRadius)+Occlusion(b,aoRadius));
                        if(!openIce){
                            const Hit c=Trace(exterior,normalize(normal*.48+across),aoRadius,Indirect,.003);
                            const Hit d=Trace(exterior,normalize(normal*.48-across),aoRadius,Indirect,.003);
                            ao=.5*ao+.25*(Occlusion(c,aoRadius)+Occlusion(d,aoRadius));
                        }
                        // The raster buffer is prelit. Protect direct sun and
                        // add explicit indirect radiance after the occlusion.
                        const float direct=saturate(dot(normal,lightRange.xyz));
                        attenuation=ao*aoWeight*lerp(.52,.19,direct);
                    }
                    float3 bounced=0,normalA=0,normalB=0;
                    if (!openIce && a.distance >= 0) {
                        normalA=Normal(a,first);
                        bounced+=DiffuseRadiance(a,normalA,lightRange.xyz);
                    }
                    if (!openIce && b.distance >= 0) {
                        normalB=Normal(b,second);
                        bounced+=DiffuseRadiance(b,normalB,lightRange.xyz);
                    }
                    bounced *= .11 * material.color * (1-material.metallic);
                    if (!openIce && (options.x&8)!=0 && material.metallic<1 && (a.distance>=0 || b.distance>=0)) {
                        // Alternate hemisphere strata so both directions are
                        // represented with at most one new shadow ray per pixel.
                        // A miss contributes zero to the two-sample average.
                        const bool both=a.distance>=0 && b.distance>=0;
                        const bool useA=both ? ((id.x+id.y)&1)==0 : a.distance>=0;
                        Hit bounce=a;
                        if(!useA)bounce=b;
                        const float3 ray=useA?first:second;
                        const float3 indirect=ShipRadiance(materials[bounce.geometry],
                            exterior+ray*bounce.distance,useA?normalA:normalB,true);
                        bounced+=indirect*saturate(material.color)*((both?1:.5)*(1-material.metallic));
                    }
                    if(material.kind==Surface){
                        reflectionSamples[pixel]=float4(bounced,attenuation)*influence;
                        reflectionGuide[pixel]=float4(normal,diffuseGuide);
                    }else color=color*(1-attenuation)+bounced;
                }
                // Dry terrain is diffuse. Even a small F0 creates a mirror at grazing angles.
                const float f0 = water ? .0204 : glass ? .04 : material.kind == Surface ? 0 : material.reflectivity;
                const float fresnel = f0 + (1 - f0) * pow(1 - saturate(dot(normal, -direction)), 5);
                if (options.w != 0 && ((water && !puddle) || glass) && geometryInfluence > 0) {
                    const float3 bent = refract(direction, normal, water ? 1.0 / 1.333 : 1.0 / 1.5);
                    const Hit through = Trace(interior, bent, water ? 110.0 : lightRange.w, Transmitted);
                    if (through.distance >= 0) {
                        float trust = 1;
                        const float encodedDepth = length(wave.xyz);
                        if (rasterWater && encodedDepth > 1.5) {
                            // Fade mismatched submerged geometry into the
                            // filtered raster refraction at wet/dry edges.
                            const float mappedDepth = clamp((encodedDepth-2)*110,0,110);
                            const float hitDepth = -dot(interior + bent*through.distance-location,geometryNormal);
                            const float error = abs(mappedDepth-hitDepth);
                            trust = smoothstep(.5,3.5,mappedDepth)
                                * (1-smoothstep(.22+mappedDepth*.10,.85+mappedDepth*.40,error))
                                * smoothstep(.55,.99,waterCoverage);
                        }
                        const float3 absorption = water ? exp(-through.distance * float3(.18, .067, .036)) : float3(.92, .96, .99);
                        const float3 light = Radiance(through, interior, bent);
                        color = lerp(color, light * absorption + color * (1 - absorption),
                            (1 - fresnel) * geometryInfluence * (water ? .86 * waterCoverage : .96)*trust);
                    }
                }
                // A single reflected ray only represents the coherent lobe.
                // Matte surfaces retain diffuse transport without a sharp image.
                const float coherent = 1-smoothstep(.18,.77,material.roughness);
                if (options.z != 0 && (water || glass || (f0 > .001 && coherent > .001))) {
                    const float weight = influence * fresnel * (water ? (puddle ? .78 : .94) * waterCoverage : glass ? .94 : .50*coherent);
                    reflectionGuide[pixel] = float4(normal,water ? -weight : weight);
                    if (((id.x + id.y) & 1) == 0) {
                        const float3 reflected = reflect(direction, normal);
                        Hit mirror;
                        mirror.distance = -1;
                        mirror.geometry = mirror.primitive = 0;
                        mirror.bary = 0;
                        if (geometryInfluence > 0) mirror = Trace(exterior, reflected, lightRange.w, Reflective);
                        float3 reflectedLight;
                        if (water) {
                            reflectedLight = WaterEnvironment(reflected);
                            if (mirror.distance >= 0) {
                                const bool terrainHit = materials[mirror.geometry].kind == Surface;
                                // Limit how much coarse, nearly tangent land
                                // hits can replace the continuous reflected sky.
                                const float terrainVisibility = terrainHit && sky.w > 0 ?
                                    smoothstep(.001,.022,dot(reflected,geometryNormal))
                                    * exp(-mirror.distance*.00012) : 1;
                                reflectedLight = lerp(reflectedLight,Radiance(mirror,exterior,reflected),
                                    geometryInfluence * terrainVisibility);
                            }
                        } else {
                            reflectedLight = mirror.distance >= 0 ? Radiance(mirror,exterior,reflected)
                                : glass || (options.x & 2) != 0 ? Environment(reflected) : color;
                        }
                        reflectionSamples[pixel] = float4(reflectedLight,min(mirror.distance,65000.0));
                    }
                }
                color = lerp(original.rgb,color,influence);
            }
        }
        // Cutout vegetation is rasterized to preserve individual gaps. Its
        // visible fragments receive occlusion from actual scene geometry.
        if(!waterTag && !puddle && options.y==0 && rasterRange>.015 && rasterRange<32 &&
           (surface.distance<0 || abs(surface.distance-rasterRange)>primarySlack)){
            const float3 location=direction*rasterRange;
            const float3 n=ReceiverNormal(id.xy,location,direction);
            const float fade=1-smoothstep(20.,32.,rasterRange);
            color=ShadeAmbient(color,fade*ObjectOcclusion(location,n,rasterRange),dot(n,lightRange.xyz));
        }
        if(lighting.x+lighting.y != 0 && options.y == 0){
            const float distance = rasterRange;
            const bool matched = !rasterWater && surface.distance>=0 &&
                abs(surface.distance-distance)<max(.08,distance*.0005);
            float3 normal = 0;
            if(rasterWater)normal=normalize(wave.xyz);
            else if(matched)normal=Normal(surface,direction);
            // The raster color is prelit. Blend its night tint with the local
            // material as an inexpensive estimate of diffuse reflectance.
            const float3 base=matched?receiver.color:float3(.27,.31,.21);
            const float3 albedo=hasFinish?base:lerp(base,clamp(original.rgb*8,.07,.8),.6);
            const float roughness=rasterWater?.31:matched?receiver.roughness:.78;
            const float metallic=matched?receiver.metallic:0;
            const float3 light=EmissiveBounce(id.xy,direction*distance,direction,normal,matched || rasterWater,
                albedo,roughness,metallic,rasterWater?.0204:.04);
            color+=light*(rasterWater?.24:1);
        }
    }
    result[pixel] = float4(clamp(color, 0, 65000), original.a);
}
