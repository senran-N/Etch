// HLSL source SHA-256 d751674135649dd505793df0cdf22424c5891ca9e7d02e351488f72628b16afa
struct Prim {
    bounds: vec4<f32>,
    clip: vec4<f32>,
    payload: vec4<u32>,
    style: vec4<u32>,
}

struct typeStructuredBufferPrim {
    member: array<Prim>,
}

struct typeStructuredBufferuint {
    member: array<u32>,
}

struct typeGlobalsVS {
    g_viewport_size: vec2<f32>,
    g_inv_viewport_size: vec2<f32>,
    g_dpi_scale: f32,
    g_time_seconds: f32,
    g_frame_index: u32,
    g_flags: u32,
}

struct VertexOutput {
    @builtin(position) member: vec4<f32>,
    @location(0) member_1: vec2<f32>,
    @location(1) member_2: vec2<f32>,
    @location(2) @interpolate(flat) member_3: vec4<f32>,
    @location(3) @interpolate(flat) member_4: vec4<f32>,
    @location(4) @interpolate(flat) member_5: vec4<u32>,
    @location(5) @interpolate(flat) member_6: vec4<f32>,
    @location(6) @interpolate(flat) member_7: vec4<f32>,
    @location(7) @interpolate(flat) member_8: vec4<f32>,
}

@group(0) @binding(0)
var<storage> g_prims: typeStructuredBufferPrim;
@group(0) @binding(1)
var<storage> g_prim_depths: typeStructuredBufferuint;
@group(1) @binding(0)
var<uniform> GlobalsVS: typeGlobalsVS;
var<private> global: u32;
var<private> global_1: u32;
var<private> global_2: vec4<f32> = vec4<f32>(0f, 0f, 0f, 1f);
var<private> outvarTEXCOORD0_: vec2<f32>;
var<private> outvarTEXCOORD1_: vec2<f32>;
var<private> outvarTEXCOORD2_: vec4<f32>;
var<private> outvarTEXCOORD3_: vec4<f32>;
var<private> outvarTEXCOORD4_: vec4<u32>;
var<private> outvarTEXCOORD5_: vec4<f32>;
var<private> outvarTEXCOORD6_: vec4<f32>;
var<private> outvarTEXCOORD7_: vec4<f32>;

fn vs_main_1() {
    var kCorners: array<vec2<f32>, 6>;
    var phi_142_: f32;
    var phi_151_: u32;
    var phi_210_: f32;
    var phi_221_: f32;
    var phi_232_: f32;
    var phi_267_: f32;
    var phi_278_: f32;
    var phi_289_: f32;
    var phi_315_: f32;
    var phi_329_: f32;
    var phi_353_: f32;
    var phi_367_: f32;
    var phi_369_: vec2<f32>;
    var phi_370_: vec4<f32>;
    var phi_382_: f32;

    let _e77 = global;
    let _e78 = global_1;
    let _e80 = GlobalsVS.g_flags;
    let _e82 = ((_e80 & 16777215u) + _e78);
    let _e86 = g_prims.member[_e82].bounds;
    let _e88 = g_prims.member[_e82].clip;
    let _e90 = g_prims.member[_e82].payload;
    let _e92 = g_prims.member[_e82].style;
    let _e95 = (_e92.x >> bitcast<u32>(4u));
    let _e98 = ((_e92.x & 262144u) != 0u);
    if _e98 {
        phi_142_ = 0f;
    } else {
        phi_142_ = (f32(((_e92.x >> bitcast<u32>(20u)) & 4095u)) * select(0.25f, -0.25f, ((_e92.x & 524288u) != 0u)));
    }
    let _e108 = phi_142_;
    if _e98 {
        phi_151_ = ((_e92.x >> bitcast<u32>(20u)) | (((_e92.x >> bitcast<u32>(14u)) & 15u) << bitcast<u32>(12u)));
    } else {
        phi_151_ = 0u;
    }
    let _e118 = phi_151_;
    kCorners = array<vec2<f32>, 6>(vec2<f32>(0f, 0f), vec2<f32>(1f, 0f), vec2<f32>(1f, 1f), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f), vec2<f32>(0f, 1f));
    let _e121 = kCorners[(_e77 % 6u)];
    let _e122 = _e86.xy;
    let _e124 = max(_e86.zw, vec2<f32>(0.0001f, 0.0001f));
    let _e127 = max(_e122, (_e88.xy - vec2<f32>(1f, 1f)));
    let _e133 = mix(_e127, max(min((_e122 + _e124), (_e88.zw + vec2<f32>(1f, 1f))), _e127), _e121);
    let _e171 = (vec4<f32>(f32((_e92.y & 255u)), f32(((_e92.y >> bitcast<u32>(8u)) & 255u)), f32(((_e92.y >> bitcast<u32>(16u)) & 255u)), f32(((_e92.y >> bitcast<u32>(24u)) & 255u))) * 0.003921569f);
    if (_e171.x <= 0.04045f) {
        phi_210_ = (_e171.x * 0.07739938f);
    } else {
        phi_210_ = pow(max(((_e171.x + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e180 = phi_210_;
    if (_e171.y <= 0.04045f) {
        phi_221_ = (_e171.y * 0.07739938f);
    } else {
        phi_221_ = pow(max(((_e171.y + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e189 = phi_221_;
    if (_e171.z <= 0.04045f) {
        phi_232_ = (_e171.z * 0.07739938f);
    } else {
        phi_232_ = pow(max(((_e171.z + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e198 = phi_232_;
    let _e200 = vec4<f32>(_e180, _e189, _e198, _e171.w);
    phi_369_ = vec2<f32>(0f, 0f);
    phi_370_ = vec4<f32>(0f, 0f, 0f, 0f);
    if ((_e95 & 33u) == 1u) {
        let _e223 = (vec4<f32>(f32((_e92.z & 255u)), f32(((_e92.z >> bitcast<u32>(8u)) & 255u)), f32(((_e92.z >> bitcast<u32>(16u)) & 255u)), f32(((_e92.z >> bitcast<u32>(24u)) & 255u))) * 0.003921569f);
        if (_e223.x <= 0.04045f) {
            phi_267_ = (_e223.x * 0.07739938f);
        } else {
            phi_267_ = pow(max(((_e223.x + 0.055f) * 0.94786733f), 0f), 2.4f);
        }
        let _e232 = phi_267_;
        if (_e223.y <= 0.04045f) {
            phi_278_ = (_e223.y * 0.07739938f);
        } else {
            phi_278_ = pow(max(((_e223.y + 0.055f) * 0.94786733f), 0f), 2.4f);
        }
        let _e241 = phi_278_;
        if (_e223.z <= 0.04045f) {
            phi_289_ = (_e223.z * 0.07739938f);
        } else {
            phi_289_ = pow(max(((_e223.z + 0.055f) * 0.94786733f), 0f), 2.4f);
        }
        let _e250 = phi_289_;
        switch bitcast<i32>(0u) {
            default: {
                let _e258 = ((_e90.w & 32768u) << bitcast<u32>(16u));
                let _e261 = (((_e90.w & 65535u) >> bitcast<u32>(10u)) & 31u);
                let _e262 = (_e90.w & 1023u);
                if (_e261 == 0u) {
                    if (_e262 == 0u) {
                        phi_329_ = bitcast<f32>(_e258);
                        break;
                    }
                    let _e266 = f32(_e262);
                    if (_e258 != 0u) {
                        phi_315_ = (_e266 * -0.000000059604645f);
                    } else {
                        phi_315_ = (_e266 * 0.000000059604645f);
                    }
                    let _e271 = phi_315_;
                    phi_329_ = _e271;
                    break;
                }
                if (_e261 == 31u) {
                    phi_329_ = bitcast<f32>(((_e258 | 2139095040u) | (_e262 << bitcast<u32>(13u))));
                    break;
                }
                phi_329_ = bitcast<f32>(((_e258 | ((_e261 + 112u) << bitcast<u32>(23u))) | (_e262 << bitcast<u32>(13u))));
                break;
            }
        }
        let _e287 = phi_329_;
        let _e289 = (_e90.w >> bitcast<u32>(16u));
        switch bitcast<i32>(0u) {
            default: {
                let _e294 = ((_e289 & 32768u) << bitcast<u32>(16u));
                let _e297 = (((_e289 & 65535u) >> bitcast<u32>(10u)) & 31u);
                let _e298 = (_e289 & 1023u);
                if (_e297 == 0u) {
                    if (_e298 == 0u) {
                        phi_367_ = bitcast<f32>(_e294);
                        break;
                    }
                    let _e302 = f32(_e298);
                    if (_e294 != 0u) {
                        phi_353_ = (_e302 * -0.000000059604645f);
                    } else {
                        phi_353_ = (_e302 * 0.000000059604645f);
                    }
                    let _e307 = phi_353_;
                    phi_367_ = _e307;
                    break;
                }
                if (_e297 == 31u) {
                    phi_367_ = bitcast<f32>(((_e294 | 2139095040u) | (_e298 << bitcast<u32>(13u))));
                    break;
                }
                phi_367_ = bitcast<f32>(((_e294 | ((_e297 + 112u) << bitcast<u32>(23u))) | (_e298 << bitcast<u32>(13u))));
                break;
            }
        }
        let _e323 = phi_367_;
        phi_369_ = vec2<f32>(_e287, _e323);
        phi_370_ = vec4<f32>(_e232, _e241, _e250, _e223.w);
    }
    let _e326 = phi_369_;
    let _e328 = phi_370_;
    if ((_e80 & 1073741824u) != 0u) {
        let _e333 = g_prim_depths.member[_e82];
        phi_382_ = (1f - (f32((_e333 + 1u)) * 0.00000011920929f));
    } else {
        phi_382_ = 0f;
    }
    let _e339 = phi_382_;
    let _e343 = GlobalsVS.g_inv_viewport_size[0i];
    let _e350 = GlobalsVS.g_inv_viewport_size[1i];
    global_2 = vec4<f32>((((_e133.x * _e343) * 2f) - 1f), (1f - ((_e133.y * _e350) * 2f)), _e339, 1f);
    outvarTEXCOORD0_ = _e133;
    outvarTEXCOORD1_ = mix((vec2<f32>(f32((_e90.x & 65535u)), f32(((_e90.x >> bitcast<u32>(16u)) & 65535u))) * 0.000015259022f), (vec2<f32>(f32((_e90.y & 65535u)), f32(((_e90.y >> bitcast<u32>(16u)) & 65535u))) * 0.000015259022f), clamp(((_e133 - _e122) / _e124), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f)));
    outvarTEXCOORD2_ = _e88;
    outvarTEXCOORD3_ = vec4<f32>(bitcast<f32>(_e92.z), bitcast<f32>(_e92.w), _e171.w, pow(clamp(dot(_e200.xyz, vec3<f32>(0.2126f, 0.7152f, 0.0722f)), 0f, 1f), 0.45454544f));
    outvarTEXCOORD4_ = vec4<u32>(((_e95 & 63u) | (_e80 & 2550136832u)), _e118, bitcast<u32>(_e108), 0u);
    outvarTEXCOORD5_ = _e200;
    outvarTEXCOORD6_ = _e328;
    outvarTEXCOORD7_ = vec4<f32>(_e86.x, _e326.x, _e326.y, 0f);
    return;
}

@vertex
fn vs_main(@builtin(vertex_index) param: u32, @builtin(instance_index) param_1: u32) -> VertexOutput {
    global = param;
    global_1 = param_1;
    vs_main_1();
    let _e13 = global_2;
    let _e14 = outvarTEXCOORD0_;
    let _e15 = outvarTEXCOORD1_;
    let _e16 = outvarTEXCOORD2_;
    let _e17 = outvarTEXCOORD3_;
    let _e18 = outvarTEXCOORD4_;
    let _e19 = outvarTEXCOORD5_;
    let _e20 = outvarTEXCOORD6_;
    let _e21 = outvarTEXCOORD7_;
    return VertexOutput(_e13, _e14, _e15, _e16, _e17, _e18, _e19, _e20, _e21);
}
