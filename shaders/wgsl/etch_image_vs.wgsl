// HLSL source SHA-256 c074296b8d82752560e9c4c4031ce13314a8890262bf1482696cfe0d240b9de1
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
    @location(1) @interpolate(flat) member_2: vec4<f32>,
    @location(2) @interpolate(flat) member_3: vec4<f32>,
    @location(3) @interpolate(flat) member_4: vec4<f32>,
    @location(4) @interpolate(flat) member_5: vec4<f32>,
    @location(5) @interpolate(flat) member_6: vec4<f32>,
    @location(6) @interpolate(flat) member_7: vec4<f32>,
    @location(7) @interpolate(flat) member_8: vec4<f32>,
    @location(8) @interpolate(flat) member_9: vec4<u32>,
    @location(9) @interpolate(flat) member_10: vec2<u32>,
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
var<private> outvarTEXCOORD1_: vec4<f32>;
var<private> outvarTEXCOORD2_: vec4<f32>;
var<private> outvarTEXCOORD3_: vec4<f32>;
var<private> outvarTEXCOORD4_: vec4<f32>;
var<private> outvarTEXCOORD5_: vec4<f32>;
var<private> outvarTEXCOORD6_: vec4<f32>;
var<private> outvarTEXCOORD7_: vec4<f32>;
var<private> outvarTEXCOORD8_: vec4<u32>;
var<private> outvarTEXCOORD9_: vec2<u32>;

fn vs_main_1() {
    var kCorners: array<vec2<f32>, 6>;
    var phi_145_: f32;
    var phi_154_: u32;
    var phi_178_: f32;
    var phi_192_: f32;
    var phi_216_: f32;
    var phi_230_: f32;
    var phi_254_: f32;
    var phi_268_: f32;
    var phi_292_: f32;
    var phi_306_: f32;
    var phi_330_: f32;
    var phi_344_: f32;
    var phi_368_: f32;
    var phi_382_: f32;
    var phi_393_: f32;
    var phi_394_: f32;
    var phi_431_: vec4<f32>;
    var phi_440_: vec4<f32>;
    var phi_462_: vec4<f32>;
    var phi_468_: bool;
    var phi_475_: vec4<f32>;
    var phi_487_: f32;
    var phi_526_: f32;
    var phi_537_: f32;
    var phi_548_: f32;
    var phi_575_: f32;
    var phi_586_: f32;
    var phi_597_: f32;

    let _e75 = global;
    let _e76 = global_1;
    let _e78 = GlobalsVS.g_flags;
    let _e80 = ((_e78 & 16777215u) + _e76);
    let _e84 = g_prims.member[_e80].bounds;
    let _e86 = g_prims.member[_e80].clip;
    let _e88 = g_prims.member[_e80].payload;
    let _e90 = g_prims.member[_e80].style;
    let _e92 = (_e90.x & 15u);
    let _e94 = (_e90.x >> bitcast<u32>(4u));
    let _e100 = ((_e90.x & 262144u) != 0u);
    if _e100 {
        phi_145_ = 0f;
    } else {
        phi_145_ = (f32(((_e90.x >> bitcast<u32>(20u)) & 4095u)) * select(0.25f, -0.25f, ((_e90.x & 524288u) != 0u)));
    }
    let _e110 = phi_145_;
    if _e100 {
        phi_154_ = ((_e90.x >> bitcast<u32>(20u)) | (((_e90.x >> bitcast<u32>(14u)) & 15u) << bitcast<u32>(12u)));
    } else {
        phi_154_ = 0u;
    }
    let _e120 = phi_154_;
    switch bitcast<i32>(0u) {
        default: {
            let _e126 = ((_e90.w & 32768u) << bitcast<u32>(16u));
            let _e129 = (((_e90.w & 65535u) >> bitcast<u32>(10u)) & 31u);
            let _e130 = (_e90.w & 1023u);
            if (_e129 == 0u) {
                if (_e130 == 0u) {
                    phi_192_ = bitcast<f32>(_e126);
                    break;
                }
                let _e134 = f32(_e130);
                if (_e126 != 0u) {
                    phi_178_ = (_e134 * -0.000000059604645f);
                } else {
                    phi_178_ = (_e134 * 0.000000059604645f);
                }
                let _e139 = phi_178_;
                phi_192_ = _e139;
                break;
            }
            if (_e129 == 31u) {
                phi_192_ = bitcast<f32>(((_e126 | 2139095040u) | (_e130 << bitcast<u32>(13u))));
                break;
            }
            phi_192_ = bitcast<f32>(((_e126 | ((_e129 + 112u) << bitcast<u32>(23u))) | (_e130 << bitcast<u32>(13u))));
            break;
        }
    }
    let _e155 = phi_192_;
    let _e157 = (_e90.w >> bitcast<u32>(16u));
    switch bitcast<i32>(0u) {
        default: {
            let _e162 = ((_e157 & 32768u) << bitcast<u32>(16u));
            let _e165 = (((_e157 & 65535u) >> bitcast<u32>(10u)) & 31u);
            let _e166 = (_e157 & 1023u);
            if (_e165 == 0u) {
                if (_e166 == 0u) {
                    phi_230_ = bitcast<f32>(_e162);
                    break;
                }
                let _e170 = f32(_e166);
                if (_e162 != 0u) {
                    phi_216_ = (_e170 * -0.000000059604645f);
                } else {
                    phi_216_ = (_e170 * 0.000000059604645f);
                }
                let _e175 = phi_216_;
                phi_230_ = _e175;
                break;
            }
            if (_e165 == 31u) {
                phi_230_ = bitcast<f32>(((_e162 | 2139095040u) | (_e166 << bitcast<u32>(13u))));
                break;
            }
            phi_230_ = bitcast<f32>(((_e162 | ((_e165 + 112u) << bitcast<u32>(23u))) | (_e166 << bitcast<u32>(13u))));
            break;
        }
    }
    let _e191 = phi_230_;
    switch bitcast<i32>(0u) {
        default: {
            let _e197 = ((_e88.z & 32768u) << bitcast<u32>(16u));
            let _e200 = (((_e88.z & 65535u) >> bitcast<u32>(10u)) & 31u);
            let _e201 = (_e88.z & 1023u);
            if (_e200 == 0u) {
                if (_e201 == 0u) {
                    phi_268_ = bitcast<f32>(_e197);
                    break;
                }
                let _e205 = f32(_e201);
                if (_e197 != 0u) {
                    phi_254_ = (_e205 * -0.000000059604645f);
                } else {
                    phi_254_ = (_e205 * 0.000000059604645f);
                }
                let _e210 = phi_254_;
                phi_268_ = _e210;
                break;
            }
            if (_e200 == 31u) {
                phi_268_ = bitcast<f32>(((_e197 | 2139095040u) | (_e201 << bitcast<u32>(13u))));
                break;
            }
            phi_268_ = bitcast<f32>(((_e197 | ((_e200 + 112u) << bitcast<u32>(23u))) | (_e201 << bitcast<u32>(13u))));
            break;
        }
    }
    let _e226 = phi_268_;
    let _e228 = (_e88.z >> bitcast<u32>(16u));
    switch bitcast<i32>(0u) {
        default: {
            let _e233 = ((_e228 & 32768u) << bitcast<u32>(16u));
            let _e236 = (((_e228 & 65535u) >> bitcast<u32>(10u)) & 31u);
            let _e237 = (_e228 & 1023u);
            if (_e236 == 0u) {
                if (_e237 == 0u) {
                    phi_306_ = bitcast<f32>(_e233);
                    break;
                }
                let _e241 = f32(_e237);
                if (_e233 != 0u) {
                    phi_292_ = (_e241 * -0.000000059604645f);
                } else {
                    phi_292_ = (_e241 * 0.000000059604645f);
                }
                let _e246 = phi_292_;
                phi_306_ = _e246;
                break;
            }
            if (_e236 == 31u) {
                phi_306_ = bitcast<f32>(((_e233 | 2139095040u) | (_e237 << bitcast<u32>(13u))));
                break;
            }
            phi_306_ = bitcast<f32>(((_e233 | ((_e236 + 112u) << bitcast<u32>(23u))) | (_e237 << bitcast<u32>(13u))));
            break;
        }
    }
    let _e262 = phi_306_;
    switch bitcast<i32>(0u) {
        default: {
            let _e268 = ((_e88.w & 32768u) << bitcast<u32>(16u));
            let _e271 = (((_e88.w & 65535u) >> bitcast<u32>(10u)) & 31u);
            let _e272 = (_e88.w & 1023u);
            if (_e271 == 0u) {
                if (_e272 == 0u) {
                    phi_344_ = bitcast<f32>(_e268);
                    break;
                }
                let _e276 = f32(_e272);
                if (_e268 != 0u) {
                    phi_330_ = (_e276 * -0.000000059604645f);
                } else {
                    phi_330_ = (_e276 * 0.000000059604645f);
                }
                let _e281 = phi_330_;
                phi_344_ = _e281;
                break;
            }
            if (_e271 == 31u) {
                phi_344_ = bitcast<f32>(((_e268 | 2139095040u) | (_e272 << bitcast<u32>(13u))));
                break;
            }
            phi_344_ = bitcast<f32>(((_e268 | ((_e271 + 112u) << bitcast<u32>(23u))) | (_e272 << bitcast<u32>(13u))));
            break;
        }
    }
    let _e297 = phi_344_;
    let _e299 = (_e88.w >> bitcast<u32>(16u));
    switch bitcast<i32>(0u) {
        default: {
            let _e304 = ((_e299 & 32768u) << bitcast<u32>(16u));
            let _e307 = (((_e299 & 65535u) >> bitcast<u32>(10u)) & 31u);
            let _e308 = (_e299 & 1023u);
            if (_e307 == 0u) {
                if (_e308 == 0u) {
                    phi_382_ = bitcast<f32>(_e304);
                    break;
                }
                let _e312 = f32(_e308);
                if (_e304 != 0u) {
                    phi_368_ = (_e312 * -0.000000059604645f);
                } else {
                    phi_368_ = (_e312 * 0.000000059604645f);
                }
                let _e317 = phi_368_;
                phi_382_ = _e317;
                break;
            }
            if (_e307 == 31u) {
                phi_382_ = bitcast<f32>(((_e304 | 2139095040u) | (_e308 << bitcast<u32>(13u))));
                break;
            }
            phi_382_ = bitcast<f32>(((_e304 | ((_e307 + 112u) << bitcast<u32>(23u))) | (_e308 << bitcast<u32>(13u))));
            break;
        }
    }
    let _e333 = phi_382_;
    let _e334 = (_e92 == 14u);
    if _e334 {
        phi_394_ = 0f;
    } else {
        phi_393_ = 1f;
        if (_e92 == 13u) {
            phi_393_ = max(1f, ((_e191 * 0.5f) + 1f));
        }
        let _e340 = phi_393_;
        phi_394_ = _e340;
    }
    let _e342 = phi_394_;
    kCorners = array<vec2<f32>, 6>(vec2<f32>(0f, 0f), vec2<f32>(1f, 0f), vec2<f32>(1f, 1f), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f), vec2<f32>(0f, 1f));
    let _e345 = kCorners[(_e75 % 6u)];
    let _e346 = _e84.xy;
    let _e347 = vec2(_e342);
    let _e351 = max((_e346 - _e347), (_e86.xy - vec2<f32>(1f, 1f)));
    let _e359 = mix(_e351, max(min(((_e346 + _e84.zw) + _e347), (_e86.zw + vec2<f32>(1f, 1f))), _e351), _e345);
    let _e360 = (_e92 == 3u);
    if _e360 {
        let _e391 = (vec2<f32>(f32((_e88.x & 65535u)), f32(((_e88.x >> bitcast<u32>(16u)) & 65535u))) * 0.000015259022f);
        let _e400 = (vec2<f32>(f32((_e88.y & 65535u)), f32(((_e88.y >> bitcast<u32>(16u)) & 65535u))) * 0.000015259022f);
        phi_462_ = vec4<f32>(_e391.x, _e391.y, _e400.x, _e400.y);
    } else {
        if (_e92 == 5u) {
            let _e374 = GlobalsVS.g_inv_viewport_size;
            phi_440_ = vec4<f32>(_e374.x, _e374.y, (1f - bitcast<f32>(_e88.x)), 0f);
        } else {
            phi_431_ = vec4<f32>(0f, 0f, 1f, 1f);
            if _e334 {
                let _e363 = GlobalsVS.g_inv_viewport_size;
                phi_431_ = vec4<f32>(_e363.x, _e363.y, bitcast<f32>(_e88.x), f32(_e88.y));
            }
            let _e372 = phi_431_;
            phi_440_ = _e372;
        }
        let _e382 = phi_440_;
        phi_462_ = _e382;
    }
    let _e407 = phi_462_;
    phi_468_ = false;
    if _e360 {
        phi_468_ = ((_e94 & 32u) != 0u);
    }
    let _e412 = phi_468_;
    phi_475_ = vec4<f32>(0f, 0f, _e155, _e191);
    if _e412 {
        phi_475_ = vec4<f32>(bitcast<f32>(_e90.z), bitcast<f32>(_e90.w), 0f, 1f);
    }
    let _e418 = phi_475_;
    if ((_e78 & 1073741824u) != 0u) {
        let _e423 = g_prim_depths.member[_e80];
        phi_487_ = (1f - (f32((_e423 + 1u)) * 0.00000011920929f));
    } else {
        phi_487_ = 0f;
    }
    let _e429 = phi_487_;
    let _e433 = GlobalsVS.g_inv_viewport_size[0i];
    let _e440 = GlobalsVS.g_inv_viewport_size[1i];
    let _e462 = (vec4<f32>(f32((_e90.y & 255u)), f32(((_e90.y >> bitcast<u32>(8u)) & 255u)), f32(((_e90.y >> bitcast<u32>(16u)) & 255u)), f32(((_e90.y >> bitcast<u32>(24u)) & 255u))) * 0.003921569f);
    if (_e462.x <= 0.04045f) {
        phi_526_ = (_e462.x * 0.07739938f);
    } else {
        phi_526_ = pow(max(((_e462.x + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e471 = phi_526_;
    if (_e462.y <= 0.04045f) {
        phi_537_ = (_e462.y * 0.07739938f);
    } else {
        phi_537_ = pow(max(((_e462.y + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e480 = phi_537_;
    if (_e462.z <= 0.04045f) {
        phi_548_ = (_e462.z * 0.07739938f);
    } else {
        phi_548_ = pow(max(((_e462.z + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e489 = phi_548_;
    let _e508 = (vec4<f32>(f32((_e90.z & 255u)), f32(((_e90.z >> bitcast<u32>(8u)) & 255u)), f32(((_e90.z >> bitcast<u32>(16u)) & 255u)), f32(((_e90.z >> bitcast<u32>(24u)) & 255u))) * 0.003921569f);
    if (_e508.x <= 0.04045f) {
        phi_575_ = (_e508.x * 0.07739938f);
    } else {
        phi_575_ = pow(max(((_e508.x + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e517 = phi_575_;
    if (_e508.y <= 0.04045f) {
        phi_586_ = (_e508.y * 0.07739938f);
    } else {
        phi_586_ = pow(max(((_e508.y + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e526 = phi_586_;
    if (_e508.z <= 0.04045f) {
        phi_597_ = (_e508.z * 0.07739938f);
    } else {
        phi_597_ = pow(max(((_e508.z + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e535 = phi_597_;
    global_2 = vec4<f32>((((_e359.x * _e433) * 2f) - 1f), (1f - ((_e359.y * _e440) * 2f)), _e429, 1f);
    outvarTEXCOORD0_ = _e359;
    outvarTEXCOORD1_ = _e84;
    outvarTEXCOORD2_ = _e86;
    outvarTEXCOORD3_ = vec4<f32>(_e226, _e262, _e297, _e333);
    outvarTEXCOORD4_ = vec4<f32>(_e471, _e480, _e489, _e462.w);
    outvarTEXCOORD5_ = vec4<f32>(_e517, _e526, _e535, _e508.w);
    outvarTEXCOORD6_ = _e407;
    outvarTEXCOORD7_ = _e418;
    outvarTEXCOORD8_ = vec4<u32>(_e92, ((_e94 & 63u) | (_e78 & 2147483648u)), ((_e90.x >> bitcast<u32>(10u)) & 15u), bitcast<u32>(_e110));
    outvarTEXCOORD9_ = vec2<u32>(_e120, _e88.y);
    return;
}

@vertex
fn vs_main(@builtin(vertex_index) param: u32, @builtin(instance_index) param_1: u32) -> VertexOutput {
    global = param;
    global_1 = param_1;
    vs_main_1();
    let _e15 = global_2;
    let _e16 = outvarTEXCOORD0_;
    let _e17 = outvarTEXCOORD1_;
    let _e18 = outvarTEXCOORD2_;
    let _e19 = outvarTEXCOORD3_;
    let _e20 = outvarTEXCOORD4_;
    let _e21 = outvarTEXCOORD5_;
    let _e22 = outvarTEXCOORD6_;
    let _e23 = outvarTEXCOORD7_;
    let _e24 = outvarTEXCOORD8_;
    let _e25 = outvarTEXCOORD9_;
    return VertexOutput(_e15, _e16, _e17, _e18, _e19, _e20, _e21, _e22, _e23, _e24, _e25);
}
