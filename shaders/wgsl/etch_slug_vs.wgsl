// HLSL source SHA-256 664adbb6159a2833b0de7b0a759c468518b6980a42d86b3c652923766bbb3427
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
    @location(6) @interpolate(flat) member_7: vec4<u32>,
    @location(7) @interpolate(flat) member_8: vec2<f32>,
    @location(8) @interpolate(flat) member_9: vec2<u32>,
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
var<private> outvarTEXCOORD6_: vec4<u32>;
var<private> outvarTEXCOORD7_: vec2<f32>;
var<private> outvarTEXCOORD8_: vec2<u32>;

fn vs_main_1() {
    var kCorners: array<vec2<f32>, 6>;
    var phi_139_: f32;
    var phi_148_: u32;
    var phi_163_: f32;
    var phi_185_: vec2<f32>;
    var phi_186_: vec2<f32>;
    var phi_226_: f32;
    var phi_237_: f32;
    var phi_248_: f32;
    var phi_274_: f32;
    var phi_288_: f32;
    var phi_312_: f32;
    var phi_326_: f32;
    var phi_328_: vec4<f32>;
    var phi_329_: vec4<f32>;
    var phi_363_: f32;
    var phi_374_: f32;
    var phi_385_: f32;
    var phi_411_: f32;
    var phi_425_: f32;
    var phi_449_: f32;
    var phi_463_: f32;
    var phi_465_: vec4<f32>;
    var phi_466_: vec4<f32>;
    var phi_472_: vec4<f32>;
    var phi_473_: vec4<f32>;
    var phi_474_: vec4<f32>;
    var phi_475_: vec4<f32>;
    var phi_487_: f32;
    var phi_525_: f32;
    var phi_536_: f32;
    var phi_547_: f32;

    let _e72 = global;
    let _e73 = global_1;
    let _e75 = GlobalsVS.g_flags;
    let _e77 = ((_e75 & 16777215u) + _e73);
    let _e81 = g_prims.member[_e77].bounds;
    let _e83 = g_prims.member[_e77].clip;
    let _e85 = g_prims.member[_e77].payload;
    let _e87 = g_prims.member[_e77].style;
    let _e89 = (_e87.x & 15u);
    let _e91 = (_e87.x >> bitcast<u32>(4u));
    let _e94 = ((_e87.x & 262144u) != 0u);
    if _e94 {
        phi_139_ = 0f;
    } else {
        phi_139_ = (f32(((_e87.x >> bitcast<u32>(20u)) & 4095u)) * select(0.25f, -0.25f, ((_e87.x & 524288u) != 0u)));
    }
    let _e104 = phi_139_;
    if _e94 {
        phi_148_ = ((_e87.x >> bitcast<u32>(20u)) | (((_e87.x >> bitcast<u32>(14u)) & 15u) << bitcast<u32>(12u)));
    } else {
        phi_148_ = 0u;
    }
    let _e114 = phi_148_;
    kCorners = array<vec2<f32>, 6>(vec2<f32>(0f, 0f), vec2<f32>(1f, 0f), vec2<f32>(1f, 1f), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f), vec2<f32>(0f, 1f));
    let _e117 = kCorners[(_e72 % 6u)];
    let _e118 = _e81.xy;
    let _e120 = _e81.zw;
    let _e123 = (_e89 == 4u);
    if _e123 {
        phi_163_ = bitcast<f32>(_e85.z);
    } else {
        phi_163_ = 0f;
    }
    let _e127 = phi_163_;
    let _e128 = cos(_e127);
    let _e129 = sin(_e127);
    phi_185_ = ((_e118 + _e120) + vec2<f32>(1f, 1f));
    phi_186_ = (_e118 - vec2<f32>(1f, 1f));
    if (_e127 != 0f) {
        let _e131 = (_e120 * 0.5f);
        let _e132 = abs(_e128);
        let _e135 = abs(_e129);
        let _e143 = (vec2<f32>(((_e132 * _e131.x) + (_e135 * _e131.y)), ((_e135 * _e131.x) + (_e132 * _e131.y))) + vec2<f32>(1f, 1f));
        let _e144 = (_e118 + _e131);
        phi_185_ = (_e144 + _e143);
        phi_186_ = (_e144 - _e143);
    }
    let _e148 = phi_185_;
    let _e150 = phi_186_;
    let _e153 = max(_e150, (_e83.xy - vec2<f32>(1f, 1f)));
    let _e158 = mix(_e153, max(min(_e148, (_e83.zw + vec2<f32>(1f, 1f))), _e153), _e117);
    if _e123 {
        if ((_e91 & 32u) != 0u) {
            phi_472_ = vec4<f32>(bitcast<f32>(_e87.z), bitcast<f32>(_e87.w), 0f, 0f);
            phi_473_ = vec4<f32>(0f, 0f, 0f, 0f);
        } else {
            phi_465_ = vec4<f32>(0f, 1f, 0f, 0f);
            phi_466_ = vec4<f32>(0f, 0f, 0f, 0f);
            if ((_e91 & 1u) != 0u) {
                let _e303 = (vec4<f32>(f32((_e87.z & 255u)), f32(((_e87.z >> bitcast<u32>(8u)) & 255u)), f32(((_e87.z >> bitcast<u32>(16u)) & 255u)), f32(((_e87.z >> bitcast<u32>(24u)) & 255u))) * 0.003921569f);
                if (_e303.x <= 0.04045f) {
                    phi_363_ = (_e303.x * 0.07739938f);
                } else {
                    phi_363_ = pow(max(((_e303.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                }
                let _e312 = phi_363_;
                if (_e303.y <= 0.04045f) {
                    phi_374_ = (_e303.y * 0.07739938f);
                } else {
                    phi_374_ = pow(max(((_e303.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                }
                let _e321 = phi_374_;
                if (_e303.z <= 0.04045f) {
                    phi_385_ = (_e303.z * 0.07739938f);
                } else {
                    phi_385_ = pow(max(((_e303.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                }
                let _e330 = phi_385_;
                switch bitcast<i32>(0u) {
                    default: {
                        let _e338 = ((_e85.w & 32768u) << bitcast<u32>(16u));
                        let _e341 = (((_e85.w & 65535u) >> bitcast<u32>(10u)) & 31u);
                        let _e342 = (_e85.w & 1023u);
                        if (_e341 == 0u) {
                            if (_e342 == 0u) {
                                phi_425_ = bitcast<f32>(_e338);
                                break;
                            }
                            let _e346 = f32(_e342);
                            if (_e338 != 0u) {
                                phi_411_ = (_e346 * -0.000000059604645f);
                            } else {
                                phi_411_ = (_e346 * 0.000000059604645f);
                            }
                            let _e351 = phi_411_;
                            phi_425_ = _e351;
                            break;
                        }
                        if (_e341 == 31u) {
                            phi_425_ = bitcast<f32>(((_e338 | 2139095040u) | (_e342 << bitcast<u32>(13u))));
                            break;
                        }
                        phi_425_ = bitcast<f32>(((_e338 | ((_e341 + 112u) << bitcast<u32>(23u))) | (_e342 << bitcast<u32>(13u))));
                        break;
                    }
                }
                let _e367 = phi_425_;
                let _e369 = (_e85.w >> bitcast<u32>(16u));
                switch bitcast<i32>(0u) {
                    default: {
                        let _e374 = ((_e369 & 32768u) << bitcast<u32>(16u));
                        let _e377 = (((_e369 & 65535u) >> bitcast<u32>(10u)) & 31u);
                        let _e378 = (_e369 & 1023u);
                        if (_e377 == 0u) {
                            if (_e378 == 0u) {
                                phi_463_ = bitcast<f32>(_e374);
                                break;
                            }
                            let _e382 = f32(_e378);
                            if (_e374 != 0u) {
                                phi_449_ = (_e382 * -0.000000059604645f);
                            } else {
                                phi_449_ = (_e382 * 0.000000059604645f);
                            }
                            let _e387 = phi_449_;
                            phi_463_ = _e387;
                            break;
                        }
                        if (_e377 == 31u) {
                            phi_463_ = bitcast<f32>(((_e374 | 2139095040u) | (_e378 << bitcast<u32>(13u))));
                            break;
                        }
                        phi_463_ = bitcast<f32>(((_e374 | ((_e377 + 112u) << bitcast<u32>(23u))) | (_e378 << bitcast<u32>(13u))));
                        break;
                    }
                }
                let _e403 = phi_463_;
                phi_465_ = vec4<f32>(_e367, _e403, 0f, 0f);
                phi_466_ = vec4<f32>(_e312, _e321, _e330, _e303.w);
            }
            let _e406 = phi_465_;
            let _e408 = phi_466_;
            phi_472_ = _e406;
            phi_473_ = _e408;
        }
        let _e415 = phi_472_;
        let _e417 = phi_473_;
        phi_474_ = _e415;
        phi_475_ = _e417;
    } else {
        phi_328_ = vec4<f32>(0f, 1f, 0f, 0f);
        phi_329_ = vec4<f32>(0f, 0f, 0f, 0f);
        if ((_e91 & 3u) != 0u) {
            let _e177 = (vec4<f32>(f32((_e85.z & 255u)), f32(((_e85.z >> bitcast<u32>(8u)) & 255u)), f32(((_e85.z >> bitcast<u32>(16u)) & 255u)), f32(((_e85.z >> bitcast<u32>(24u)) & 255u))) * 0.003921569f);
            if (_e177.x <= 0.04045f) {
                phi_226_ = (_e177.x * 0.07739938f);
            } else {
                phi_226_ = pow(max(((_e177.x + 0.055f) * 0.94786733f), 0f), 2.4f);
            }
            let _e186 = phi_226_;
            if (_e177.y <= 0.04045f) {
                phi_237_ = (_e177.y * 0.07739938f);
            } else {
                phi_237_ = pow(max(((_e177.y + 0.055f) * 0.94786733f), 0f), 2.4f);
            }
            let _e195 = phi_237_;
            if (_e177.z <= 0.04045f) {
                phi_248_ = (_e177.z * 0.07739938f);
            } else {
                phi_248_ = pow(max(((_e177.z + 0.055f) * 0.94786733f), 0f), 2.4f);
            }
            let _e204 = phi_248_;
            switch bitcast<i32>(0u) {
                default: {
                    let _e212 = ((_e85.w & 32768u) << bitcast<u32>(16u));
                    let _e215 = (((_e85.w & 65535u) >> bitcast<u32>(10u)) & 31u);
                    let _e216 = (_e85.w & 1023u);
                    if (_e215 == 0u) {
                        if (_e216 == 0u) {
                            phi_288_ = bitcast<f32>(_e212);
                            break;
                        }
                        let _e220 = f32(_e216);
                        if (_e212 != 0u) {
                            phi_274_ = (_e220 * -0.000000059604645f);
                        } else {
                            phi_274_ = (_e220 * 0.000000059604645f);
                        }
                        let _e225 = phi_274_;
                        phi_288_ = _e225;
                        break;
                    }
                    if (_e215 == 31u) {
                        phi_288_ = bitcast<f32>(((_e212 | 2139095040u) | (_e216 << bitcast<u32>(13u))));
                        break;
                    }
                    phi_288_ = bitcast<f32>(((_e212 | ((_e215 + 112u) << bitcast<u32>(23u))) | (_e216 << bitcast<u32>(13u))));
                    break;
                }
            }
            let _e241 = phi_288_;
            let _e243 = (_e85.w >> bitcast<u32>(16u));
            switch bitcast<i32>(0u) {
                default: {
                    let _e248 = ((_e243 & 32768u) << bitcast<u32>(16u));
                    let _e251 = (((_e243 & 65535u) >> bitcast<u32>(10u)) & 31u);
                    let _e252 = (_e243 & 1023u);
                    if (_e251 == 0u) {
                        if (_e252 == 0u) {
                            phi_326_ = bitcast<f32>(_e248);
                            break;
                        }
                        let _e256 = f32(_e252);
                        if (_e248 != 0u) {
                            phi_312_ = (_e256 * -0.000000059604645f);
                        } else {
                            phi_312_ = (_e256 * 0.000000059604645f);
                        }
                        let _e261 = phi_312_;
                        phi_326_ = _e261;
                        break;
                    }
                    if (_e251 == 31u) {
                        phi_326_ = bitcast<f32>(((_e248 | 2139095040u) | (_e252 << bitcast<u32>(13u))));
                        break;
                    }
                    phi_326_ = bitcast<f32>(((_e248 | ((_e251 + 112u) << bitcast<u32>(23u))) | (_e252 << bitcast<u32>(13u))));
                    break;
                }
            }
            let _e277 = phi_326_;
            phi_328_ = vec4<f32>(_e241, _e277, 0f, 0f);
            phi_329_ = vec4<f32>(_e186, _e195, _e204, _e177.w);
        }
        let _e280 = phi_328_;
        let _e282 = phi_329_;
        phi_474_ = _e280;
        phi_475_ = _e282;
    }
    let _e419 = phi_474_;
    let _e421 = phi_475_;
    if ((_e75 & 1073741824u) != 0u) {
        let _e426 = g_prim_depths.member[_e77];
        phi_487_ = (1f - (f32((_e426 + 1u)) * 0.00000011920929f));
    } else {
        phi_487_ = 0f;
    }
    let _e432 = phi_487_;
    let _e436 = GlobalsVS.g_inv_viewport_size[0i];
    let _e443 = GlobalsVS.g_inv_viewport_size[1i];
    let _e464 = (vec4<f32>(f32((_e87.y & 255u)), f32(((_e87.y >> bitcast<u32>(8u)) & 255u)), f32(((_e87.y >> bitcast<u32>(16u)) & 255u)), f32(((_e87.y >> bitcast<u32>(24u)) & 255u))) * 0.003921569f);
    if (_e464.x <= 0.04045f) {
        phi_525_ = (_e464.x * 0.07739938f);
    } else {
        phi_525_ = pow(max(((_e464.x + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e473 = phi_525_;
    if (_e464.y <= 0.04045f) {
        phi_536_ = (_e464.y * 0.07739938f);
    } else {
        phi_536_ = pow(max(((_e464.y + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e482 = phi_536_;
    if (_e464.z <= 0.04045f) {
        phi_547_ = (_e464.z * 0.07739938f);
    } else {
        phi_547_ = pow(max(((_e464.z + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e491 = phi_547_;
    global_2 = vec4<f32>((((_e158.x * _e436) * 2f) - 1f), (1f - ((_e158.y * _e443) * 2f)), _e432, 1f);
    outvarTEXCOORD0_ = _e158;
    outvarTEXCOORD1_ = _e81;
    outvarTEXCOORD2_ = _e83;
    outvarTEXCOORD3_ = vec4<f32>(_e473, _e482, _e491, _e464.w);
    outvarTEXCOORD4_ = _e421;
    outvarTEXCOORD5_ = _e419;
    outvarTEXCOORD6_ = vec4<u32>(_e89, ((_e91 & 63u) | (_e75 & 2147483648u)), _e114, bitcast<u32>(_e104));
    outvarTEXCOORD7_ = vec2<f32>(_e128, _e129);
    outvarTEXCOORD8_ = vec2<u32>(_e85.x, _e85.y);
    return;
}

@vertex
fn vs_main(@builtin(vertex_index) param: u32, @builtin(instance_index) param_1: u32) -> VertexOutput {
    global = param;
    global_1 = param_1;
    vs_main_1();
    let _e14 = global_2;
    let _e15 = outvarTEXCOORD0_;
    let _e16 = outvarTEXCOORD1_;
    let _e17 = outvarTEXCOORD2_;
    let _e18 = outvarTEXCOORD3_;
    let _e19 = outvarTEXCOORD4_;
    let _e20 = outvarTEXCOORD5_;
    let _e21 = outvarTEXCOORD6_;
    let _e22 = outvarTEXCOORD7_;
    let _e23 = outvarTEXCOORD8_;
    return VertexOutput(_e14, _e15, _e16, _e17, _e18, _e19, _e20, _e21, _e22, _e23);
}
