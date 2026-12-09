// HLSL source SHA-256 c65ed70dc87e0707415137d11f387a371abd2dfc4dd3dcf1b2256b970a97e0b2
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
    @location(9) @interpolate(flat) member_10: vec2<f32>,
    @location(10) @interpolate(flat) member_11: vec4<u32>,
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
var<private> outvarTEXCOORD9_: vec2<f32>;
var<private> outvarTEXCOORD10_: vec4<u32>;

fn vs_main_1() {
    var kCorners: array<vec2<f32>, 6>;
    var phi_139_: f32;
    var phi_148_: u32;
    var phi_172_: f32;
    var phi_186_: f32;
    var phi_210_: f32;
    var phi_224_: f32;
    var phi_249_: f32;
    var phi_263_: f32;
    var phi_287_: f32;
    var phi_301_: f32;
    var phi_325_: f32;
    var phi_339_: f32;
    var phi_363_: f32;
    var phi_377_: f32;
    var phi_392_: f32;
    var phi_393_: f32;
    var phi_411_: bool;
    var phi_417_: f32;
    var phi_418_: f32;
    var phi_440_: vec2<f32>;
    var phi_441_: vec2<f32>;
    var phi_445_: vec2<f32>;
    var phi_490_: f32;
    var phi_501_: f32;
    var phi_512_: f32;
    var phi_538_: f32;
    var phi_552_: f32;
    var phi_576_: f32;
    var phi_590_: f32;
    var phi_592_: vec2<f32>;
    var phi_593_: vec4<f32>;
    var phi_618_: f32;
    var phi_632_: f32;
    var phi_656_: f32;
    var phi_670_: f32;
    var phi_672_: u32;
    var phi_673_: vec2<f32>;
    var phi_674_: vec4<f32>;
    var phi_698_: f32;
    var phi_712_: f32;
    var phi_736_: f32;
    var phi_750_: f32;
    var phi_775_: f32;
    var phi_789_: f32;
    var phi_791_: u32;
    var phi_792_: vec2<f32>;
    var phi_793_: vec2<f32>;
    var phi_794_: vec4<f32>;
    var phi_806_: f32;
    var phi_845_: f32;
    var phi_856_: f32;
    var phi_867_: f32;
    var phi_894_: f32;
    var phi_905_: f32;
    var phi_916_: f32;

    let _e74 = global;
    let _e75 = global_1;
    let _e77 = GlobalsVS.g_flags;
    let _e79 = ((_e77 & 16777215u) + _e75);
    let _e83 = g_prims.member[_e79].bounds;
    let _e85 = g_prims.member[_e79].clip;
    let _e87 = g_prims.member[_e79].payload;
    let _e89 = g_prims.member[_e79].style;
    let _e91 = (_e89.x & 15u);
    let _e93 = (_e89.x >> bitcast<u32>(4u));
    let _e96 = ((_e89.x & 262144u) != 0u);
    if _e96 {
        phi_139_ = 0f;
    } else {
        phi_139_ = (f32(((_e89.x >> bitcast<u32>(20u)) & 4095u)) * select(0.25f, -0.25f, ((_e89.x & 524288u) != 0u)));
    }
    let _e106 = phi_139_;
    if _e96 {
        phi_148_ = ((_e89.x >> bitcast<u32>(20u)) | (((_e89.x >> bitcast<u32>(14u)) & 15u) << bitcast<u32>(12u)));
    } else {
        phi_148_ = 0u;
    }
    let _e116 = phi_148_;
    switch bitcast<i32>(0u) {
        default: {
            let _e122 = ((_e89.w & 32768u) << bitcast<u32>(16u));
            let _e125 = (((_e89.w & 65535u) >> bitcast<u32>(10u)) & 31u);
            let _e126 = (_e89.w & 1023u);
            if (_e125 == 0u) {
                if (_e126 == 0u) {
                    phi_186_ = bitcast<f32>(_e122);
                    break;
                }
                let _e130 = f32(_e126);
                if (_e122 != 0u) {
                    phi_172_ = (_e130 * -0.000000059604645f);
                } else {
                    phi_172_ = (_e130 * 0.000000059604645f);
                }
                let _e135 = phi_172_;
                phi_186_ = _e135;
                break;
            }
            if (_e125 == 31u) {
                phi_186_ = bitcast<f32>(((_e122 | 2139095040u) | (_e126 << bitcast<u32>(13u))));
                break;
            }
            phi_186_ = bitcast<f32>(((_e122 | ((_e125 + 112u) << bitcast<u32>(23u))) | (_e126 << bitcast<u32>(13u))));
            break;
        }
    }
    let _e151 = phi_186_;
    let _e153 = (_e89.w >> bitcast<u32>(16u));
    switch bitcast<i32>(0u) {
        default: {
            let _e158 = ((_e153 & 32768u) << bitcast<u32>(16u));
            let _e161 = (((_e153 & 65535u) >> bitcast<u32>(10u)) & 31u);
            let _e162 = (_e153 & 1023u);
            if (_e161 == 0u) {
                if (_e162 == 0u) {
                    phi_224_ = bitcast<f32>(_e158);
                    break;
                }
                let _e166 = f32(_e162);
                if (_e158 != 0u) {
                    phi_210_ = (_e166 * -0.000000059604645f);
                } else {
                    phi_210_ = (_e166 * 0.000000059604645f);
                }
                let _e171 = phi_210_;
                phi_224_ = _e171;
                break;
            }
            if (_e161 == 31u) {
                phi_224_ = bitcast<f32>(((_e158 | 2139095040u) | (_e162 << bitcast<u32>(13u))));
                break;
            }
            phi_224_ = bitcast<f32>(((_e158 | ((_e161 + 112u) << bitcast<u32>(23u))) | (_e162 << bitcast<u32>(13u))));
            break;
        }
    }
    let _e187 = phi_224_;
    let _e188 = vec2<f32>(_e151, _e187);
    switch bitcast<i32>(0u) {
        default: {
            let _e194 = ((_e87.z & 32768u) << bitcast<u32>(16u));
            let _e197 = (((_e87.z & 65535u) >> bitcast<u32>(10u)) & 31u);
            let _e198 = (_e87.z & 1023u);
            if (_e197 == 0u) {
                if (_e198 == 0u) {
                    phi_263_ = bitcast<f32>(_e194);
                    break;
                }
                let _e202 = f32(_e198);
                if (_e194 != 0u) {
                    phi_249_ = (_e202 * -0.000000059604645f);
                } else {
                    phi_249_ = (_e202 * 0.000000059604645f);
                }
                let _e207 = phi_249_;
                phi_263_ = _e207;
                break;
            }
            if (_e197 == 31u) {
                phi_263_ = bitcast<f32>(((_e194 | 2139095040u) | (_e198 << bitcast<u32>(13u))));
                break;
            }
            phi_263_ = bitcast<f32>(((_e194 | ((_e197 + 112u) << bitcast<u32>(23u))) | (_e198 << bitcast<u32>(13u))));
            break;
        }
    }
    let _e223 = phi_263_;
    let _e225 = (_e87.z >> bitcast<u32>(16u));
    switch bitcast<i32>(0u) {
        default: {
            let _e230 = ((_e225 & 32768u) << bitcast<u32>(16u));
            let _e233 = (((_e225 & 65535u) >> bitcast<u32>(10u)) & 31u);
            let _e234 = (_e225 & 1023u);
            if (_e233 == 0u) {
                if (_e234 == 0u) {
                    phi_301_ = bitcast<f32>(_e230);
                    break;
                }
                let _e238 = f32(_e234);
                if (_e230 != 0u) {
                    phi_287_ = (_e238 * -0.000000059604645f);
                } else {
                    phi_287_ = (_e238 * 0.000000059604645f);
                }
                let _e243 = phi_287_;
                phi_301_ = _e243;
                break;
            }
            if (_e233 == 31u) {
                phi_301_ = bitcast<f32>(((_e230 | 2139095040u) | (_e234 << bitcast<u32>(13u))));
                break;
            }
            phi_301_ = bitcast<f32>(((_e230 | ((_e233 + 112u) << bitcast<u32>(23u))) | (_e234 << bitcast<u32>(13u))));
            break;
        }
    }
    let _e259 = phi_301_;
    switch bitcast<i32>(0u) {
        default: {
            let _e265 = ((_e87.w & 32768u) << bitcast<u32>(16u));
            let _e268 = (((_e87.w & 65535u) >> bitcast<u32>(10u)) & 31u);
            let _e269 = (_e87.w & 1023u);
            if (_e268 == 0u) {
                if (_e269 == 0u) {
                    phi_339_ = bitcast<f32>(_e265);
                    break;
                }
                let _e273 = f32(_e269);
                if (_e265 != 0u) {
                    phi_325_ = (_e273 * -0.000000059604645f);
                } else {
                    phi_325_ = (_e273 * 0.000000059604645f);
                }
                let _e278 = phi_325_;
                phi_339_ = _e278;
                break;
            }
            if (_e268 == 31u) {
                phi_339_ = bitcast<f32>(((_e265 | 2139095040u) | (_e269 << bitcast<u32>(13u))));
                break;
            }
            phi_339_ = bitcast<f32>(((_e265 | ((_e268 + 112u) << bitcast<u32>(23u))) | (_e269 << bitcast<u32>(13u))));
            break;
        }
    }
    let _e294 = phi_339_;
    let _e296 = (_e87.w >> bitcast<u32>(16u));
    switch bitcast<i32>(0u) {
        default: {
            let _e301 = ((_e296 & 32768u) << bitcast<u32>(16u));
            let _e304 = (((_e296 & 65535u) >> bitcast<u32>(10u)) & 31u);
            let _e305 = (_e296 & 1023u);
            if (_e304 == 0u) {
                if (_e305 == 0u) {
                    phi_377_ = bitcast<f32>(_e301);
                    break;
                }
                let _e309 = f32(_e305);
                if (_e301 != 0u) {
                    phi_363_ = (_e309 * -0.000000059604645f);
                } else {
                    phi_363_ = (_e309 * 0.000000059604645f);
                }
                let _e314 = phi_363_;
                phi_377_ = _e314;
                break;
            }
            if (_e304 == 31u) {
                phi_377_ = bitcast<f32>(((_e301 | 2139095040u) | (_e305 << bitcast<u32>(13u))));
                break;
            }
            phi_377_ = bitcast<f32>(((_e301 | ((_e304 + 112u) << bitcast<u32>(23u))) | (_e305 << bitcast<u32>(13u))));
            break;
        }
    }
    let _e330 = phi_377_;
    let _e333 = select(1f, 0f, ((_e77 & 536870912u) != 0u));
    let _e334 = (_e91 == 1u);
    phi_393_ = _e333;
    if _e334 {
        if ((_e93 & 1u) != 0u) {
            phi_392_ = 1f;
        } else {
            phi_392_ = ((max(_e187, 0.5f) * 2f) + 2f);
        }
        let _e341 = phi_392_;
        phi_393_ = _e341;
    }
    let _e343 = phi_393_;
    kCorners = array<vec2<f32>, 6>(vec2<f32>(0f, 0f), vec2<f32>(1f, 0f), vec2<f32>(1f, 1f), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f), vec2<f32>(0f, 1f));
    let _e346 = kCorners[(_e74 % 6u)];
    let _e347 = _e83.xy;
    let _e348 = vec2(_e343);
    let _e350 = _e83.zw;
    let _e353 = (_e91 == 10u);
    if _e353 {
        phi_418_ = _e187;
    } else {
        phi_411_ = false;
        if _e334 {
            phi_411_ = (_e89.z != 0u);
        }
        let _e357 = phi_411_;
        if _e357 {
            phi_417_ = bitcast<f32>(_e89.z);
        } else {
            phi_417_ = 0f;
        }
        let _e361 = phi_417_;
        phi_418_ = _e361;
    }
    let _e363 = phi_418_;
    let _e364 = cos(_e363);
    let _e365 = sin(_e363);
    phi_440_ = ((_e347 + _e350) + _e348);
    phi_441_ = (_e347 - _e348);
    if (_e363 != 0f) {
        let _e367 = (_e350 * 0.5f);
        let _e368 = abs(_e364);
        let _e371 = abs(_e365);
        let _e379 = (vec2<f32>(((_e368 * _e367.x) + (_e371 * _e367.y)), ((_e371 * _e367.x) + (_e368 * _e367.y))) + _e348);
        let _e380 = (_e347 + _e367);
        phi_440_ = (_e380 + _e379);
        phi_441_ = (_e380 - _e379);
    }
    let _e384 = phi_440_;
    let _e386 = phi_441_;
    phi_445_ = _e188;
    if _e353 {
        phi_445_ = vec2<f32>(_e188.x, 1f);
    }
    let _e391 = phi_445_;
    let _e393 = vec2(_e333);
    let _e395 = max(_e386, (_e85.xy - _e393));
    let _e400 = mix(_e395, max(min(_e384, (_e85.zw + _e393)), _e395), _e346);
    if _e334 {
        switch bitcast<i32>(0u) {
            default: {
                let _e610 = ((_e87.x & 32768u) << bitcast<u32>(16u));
                let _e613 = (((_e87.x & 65535u) >> bitcast<u32>(10u)) & 31u);
                let _e614 = (_e87.x & 1023u);
                if (_e613 == 0u) {
                    if (_e614 == 0u) {
                        phi_712_ = bitcast<f32>(_e610);
                        break;
                    }
                    let _e618 = f32(_e614);
                    if (_e610 != 0u) {
                        phi_698_ = (_e618 * -0.000000059604645f);
                    } else {
                        phi_698_ = (_e618 * 0.000000059604645f);
                    }
                    let _e623 = phi_698_;
                    phi_712_ = _e623;
                    break;
                }
                if (_e613 == 31u) {
                    phi_712_ = bitcast<f32>(((_e610 | 2139095040u) | (_e614 << bitcast<u32>(13u))));
                    break;
                }
                phi_712_ = bitcast<f32>(((_e610 | ((_e613 + 112u) << bitcast<u32>(23u))) | (_e614 << bitcast<u32>(13u))));
                break;
            }
        }
        let _e639 = phi_712_;
        let _e641 = (_e87.x >> bitcast<u32>(16u));
        switch bitcast<i32>(0u) {
            default: {
                let _e646 = ((_e641 & 32768u) << bitcast<u32>(16u));
                let _e649 = (((_e641 & 65535u) >> bitcast<u32>(10u)) & 31u);
                let _e650 = (_e641 & 1023u);
                if (_e649 == 0u) {
                    if (_e650 == 0u) {
                        phi_750_ = bitcast<f32>(_e646);
                        break;
                    }
                    let _e654 = f32(_e650);
                    if (_e646 != 0u) {
                        phi_736_ = (_e654 * -0.000000059604645f);
                    } else {
                        phi_736_ = (_e654 * 0.000000059604645f);
                    }
                    let _e659 = phi_736_;
                    phi_750_ = _e659;
                    break;
                }
                if (_e649 == 31u) {
                    phi_750_ = bitcast<f32>(((_e646 | 2139095040u) | (_e650 << bitcast<u32>(13u))));
                    break;
                }
                phi_750_ = bitcast<f32>(((_e646 | ((_e649 + 112u) << bitcast<u32>(23u))) | (_e650 << bitcast<u32>(13u))));
                break;
            }
        }
        let _e675 = phi_750_;
        switch bitcast<i32>(0u) {
            default: {
                let _e682 = ((_e87.y & 32768u) << bitcast<u32>(16u));
                let _e685 = (((_e87.y & 65535u) >> bitcast<u32>(10u)) & 31u);
                let _e686 = (_e87.y & 1023u);
                if (_e685 == 0u) {
                    if (_e686 == 0u) {
                        phi_789_ = bitcast<f32>(_e682);
                        break;
                    }
                    let _e690 = f32(_e686);
                    if (_e682 != 0u) {
                        phi_775_ = (_e690 * -0.000000059604645f);
                    } else {
                        phi_775_ = (_e690 * 0.000000059604645f);
                    }
                    let _e695 = phi_775_;
                    phi_789_ = _e695;
                    break;
                }
                if (_e685 == 31u) {
                    phi_789_ = bitcast<f32>(((_e682 | 2139095040u) | (_e686 << bitcast<u32>(13u))));
                    break;
                }
                phi_789_ = bitcast<f32>(((_e682 | ((_e685 + 112u) << bitcast<u32>(23u))) | (_e686 << bitcast<u32>(13u))));
                break;
            }
        }
        let _e711 = phi_789_;
        phi_791_ = 0u;
        phi_792_ = vec2<f32>(_e711, _e391.y);
        phi_793_ = vec2<f32>(_e639, _e675);
        phi_794_ = vec4<f32>(0f, 0f, 0f, 0f);
    } else {
        let _e401 = (_e93 & 3u);
        if (_e401 == 3u) {
            switch bitcast<i32>(0u) {
                default: {
                    let _e532 = ((_e87.y & 32768u) << bitcast<u32>(16u));
                    let _e535 = (((_e87.y & 65535u) >> bitcast<u32>(10u)) & 31u);
                    let _e536 = (_e87.y & 1023u);
                    if (_e535 == 0u) {
                        if (_e536 == 0u) {
                            phi_632_ = bitcast<f32>(_e532);
                            break;
                        }
                        let _e540 = f32(_e536);
                        if (_e532 != 0u) {
                            phi_618_ = (_e540 * -0.000000059604645f);
                        } else {
                            phi_618_ = (_e540 * 0.000000059604645f);
                        }
                        let _e545 = phi_618_;
                        phi_632_ = _e545;
                        break;
                    }
                    if (_e535 == 31u) {
                        phi_632_ = bitcast<f32>(((_e532 | 2139095040u) | (_e536 << bitcast<u32>(13u))));
                        break;
                    }
                    phi_632_ = bitcast<f32>(((_e532 | ((_e535 + 112u) << bitcast<u32>(23u))) | (_e536 << bitcast<u32>(13u))));
                    break;
                }
            }
            let _e561 = phi_632_;
            let _e563 = (_e87.y >> bitcast<u32>(16u));
            switch bitcast<i32>(0u) {
                default: {
                    let _e568 = ((_e563 & 32768u) << bitcast<u32>(16u));
                    let _e571 = (((_e563 & 65535u) >> bitcast<u32>(10u)) & 31u);
                    let _e572 = (_e563 & 1023u);
                    if (_e571 == 0u) {
                        if (_e572 == 0u) {
                            phi_670_ = bitcast<f32>(_e568);
                            break;
                        }
                        let _e576 = f32(_e572);
                        if (_e568 != 0u) {
                            phi_656_ = (_e576 * -0.000000059604645f);
                        } else {
                            phi_656_ = (_e576 * 0.000000059604645f);
                        }
                        let _e581 = phi_656_;
                        phi_670_ = _e581;
                        break;
                    }
                    if (_e571 == 31u) {
                        phi_670_ = bitcast<f32>(((_e568 | 2139095040u) | (_e572 << bitcast<u32>(13u))));
                        break;
                    }
                    phi_670_ = bitcast<f32>(((_e568 | ((_e571 + 112u) << bitcast<u32>(23u))) | (_e572 << bitcast<u32>(13u))));
                    break;
                }
            }
            let _e597 = phi_670_;
            phi_672_ = _e87.x;
            phi_673_ = vec2<f32>(_e561, _e597);
            phi_674_ = vec4<f32>(0f, 0f, 0f, 0f);
        } else {
            phi_592_ = vec2<f32>(0f, 1f);
            phi_593_ = vec4<f32>(0f, 0f, 0f, 0f);
            if (_e401 != 0u) {
                let _e420 = (vec4<f32>(f32((_e87.x & 255u)), f32(((_e87.x >> bitcast<u32>(8u)) & 255u)), f32(((_e87.x >> bitcast<u32>(16u)) & 255u)), f32(((_e87.x >> bitcast<u32>(24u)) & 255u))) * 0.003921569f);
                if (_e420.x <= 0.04045f) {
                    phi_490_ = (_e420.x * 0.07739938f);
                } else {
                    phi_490_ = pow(max(((_e420.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                }
                let _e429 = phi_490_;
                if (_e420.y <= 0.04045f) {
                    phi_501_ = (_e420.y * 0.07739938f);
                } else {
                    phi_501_ = pow(max(((_e420.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                }
                let _e438 = phi_501_;
                if (_e420.z <= 0.04045f) {
                    phi_512_ = (_e420.z * 0.07739938f);
                } else {
                    phi_512_ = pow(max(((_e420.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                }
                let _e447 = phi_512_;
                switch bitcast<i32>(0u) {
                    default: {
                        let _e455 = ((_e87.y & 32768u) << bitcast<u32>(16u));
                        let _e458 = (((_e87.y & 65535u) >> bitcast<u32>(10u)) & 31u);
                        let _e459 = (_e87.y & 1023u);
                        if (_e458 == 0u) {
                            if (_e459 == 0u) {
                                phi_552_ = bitcast<f32>(_e455);
                                break;
                            }
                            let _e463 = f32(_e459);
                            if (_e455 != 0u) {
                                phi_538_ = (_e463 * -0.000000059604645f);
                            } else {
                                phi_538_ = (_e463 * 0.000000059604645f);
                            }
                            let _e468 = phi_538_;
                            phi_552_ = _e468;
                            break;
                        }
                        if (_e458 == 31u) {
                            phi_552_ = bitcast<f32>(((_e455 | 2139095040u) | (_e459 << bitcast<u32>(13u))));
                            break;
                        }
                        phi_552_ = bitcast<f32>(((_e455 | ((_e458 + 112u) << bitcast<u32>(23u))) | (_e459 << bitcast<u32>(13u))));
                        break;
                    }
                }
                let _e484 = phi_552_;
                let _e486 = (_e87.y >> bitcast<u32>(16u));
                switch bitcast<i32>(0u) {
                    default: {
                        let _e491 = ((_e486 & 32768u) << bitcast<u32>(16u));
                        let _e494 = (((_e486 & 65535u) >> bitcast<u32>(10u)) & 31u);
                        let _e495 = (_e486 & 1023u);
                        if (_e494 == 0u) {
                            if (_e495 == 0u) {
                                phi_590_ = bitcast<f32>(_e491);
                                break;
                            }
                            let _e499 = f32(_e495);
                            if (_e491 != 0u) {
                                phi_576_ = (_e499 * -0.000000059604645f);
                            } else {
                                phi_576_ = (_e499 * 0.000000059604645f);
                            }
                            let _e504 = phi_576_;
                            phi_590_ = _e504;
                            break;
                        }
                        if (_e494 == 31u) {
                            phi_590_ = bitcast<f32>(((_e491 | 2139095040u) | (_e495 << bitcast<u32>(13u))));
                            break;
                        }
                        phi_590_ = bitcast<f32>(((_e491 | ((_e494 + 112u) << bitcast<u32>(23u))) | (_e495 << bitcast<u32>(13u))));
                        break;
                    }
                }
                let _e520 = phi_590_;
                phi_592_ = vec2<f32>(_e484, _e520);
                phi_593_ = vec4<f32>(_e429, _e438, _e447, _e420.w);
            }
            let _e523 = phi_592_;
            let _e525 = phi_593_;
            phi_672_ = 0u;
            phi_673_ = _e523;
            phi_674_ = _e525;
        }
        let _e600 = phi_672_;
        let _e602 = phi_673_;
        let _e604 = phi_674_;
        phi_791_ = _e600;
        phi_792_ = _e391;
        phi_793_ = _e602;
        phi_794_ = _e604;
    }
    let _e716 = phi_791_;
    let _e718 = phi_792_;
    let _e720 = phi_793_;
    let _e722 = phi_794_;
    if ((_e77 & 1073741824u) != 0u) {
        let _e727 = g_prim_depths.member[_e79];
        phi_806_ = (1f - (f32((_e727 + 1u)) * 0.00000011920929f));
    } else {
        phi_806_ = 0f;
    }
    let _e733 = phi_806_;
    let _e737 = GlobalsVS.g_inv_viewport_size[0i];
    let _e744 = GlobalsVS.g_inv_viewport_size[1i];
    let _e766 = (vec4<f32>(f32((_e89.y & 255u)), f32(((_e89.y >> bitcast<u32>(8u)) & 255u)), f32(((_e89.y >> bitcast<u32>(16u)) & 255u)), f32(((_e89.y >> bitcast<u32>(24u)) & 255u))) * 0.003921569f);
    if (_e766.x <= 0.04045f) {
        phi_845_ = (_e766.x * 0.07739938f);
    } else {
        phi_845_ = pow(max(((_e766.x + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e775 = phi_845_;
    if (_e766.y <= 0.04045f) {
        phi_856_ = (_e766.y * 0.07739938f);
    } else {
        phi_856_ = pow(max(((_e766.y + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e784 = phi_856_;
    if (_e766.z <= 0.04045f) {
        phi_867_ = (_e766.z * 0.07739938f);
    } else {
        phi_867_ = pow(max(((_e766.z + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e793 = phi_867_;
    let _e812 = (vec4<f32>(f32((_e89.z & 255u)), f32(((_e89.z >> bitcast<u32>(8u)) & 255u)), f32(((_e89.z >> bitcast<u32>(16u)) & 255u)), f32(((_e89.z >> bitcast<u32>(24u)) & 255u))) * 0.003921569f);
    if (_e812.x <= 0.04045f) {
        phi_894_ = (_e812.x * 0.07739938f);
    } else {
        phi_894_ = pow(max(((_e812.x + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e821 = phi_894_;
    if (_e812.y <= 0.04045f) {
        phi_905_ = (_e812.y * 0.07739938f);
    } else {
        phi_905_ = pow(max(((_e812.y + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e830 = phi_905_;
    if (_e812.z <= 0.04045f) {
        phi_916_ = (_e812.z * 0.07739938f);
    } else {
        phi_916_ = pow(max(((_e812.z + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e839 = phi_916_;
    global_2 = vec4<f32>((((_e400.x * _e737) * 2f) - 1f), (1f - ((_e400.y * _e744) * 2f)), _e733, 1f);
    outvarTEXCOORD0_ = _e400;
    outvarTEXCOORD1_ = _e83;
    outvarTEXCOORD2_ = _e85;
    outvarTEXCOORD3_ = vec4<f32>(_e223, _e259, _e294, _e330);
    outvarTEXCOORD4_ = vec4<f32>(_e775, _e784, _e793, _e766.w);
    outvarTEXCOORD5_ = _e722;
    outvarTEXCOORD6_ = vec4<f32>(_e821, _e830, _e839, _e812.w);
    outvarTEXCOORD7_ = vec4<f32>(_e720.x, _e720.y, _e718.x, _e718.y);
    outvarTEXCOORD8_ = vec4<u32>(_e91, ((_e93 & 63u) | (_e77 & 2684354560u)), _e116, bitcast<u32>(_e106));
    outvarTEXCOORD9_ = vec2<f32>(_e364, _e365);
    outvarTEXCOORD10_ = vec4<u32>(_e716, 0u, 0u, 0u);
    return;
}

@vertex
fn vs_main(@builtin(vertex_index) param: u32, @builtin(instance_index) param_1: u32) -> VertexOutput {
    global = param;
    global_1 = param_1;
    vs_main_1();
    let _e16 = global_2;
    let _e17 = outvarTEXCOORD0_;
    let _e18 = outvarTEXCOORD1_;
    let _e19 = outvarTEXCOORD2_;
    let _e20 = outvarTEXCOORD3_;
    let _e21 = outvarTEXCOORD4_;
    let _e22 = outvarTEXCOORD5_;
    let _e23 = outvarTEXCOORD6_;
    let _e24 = outvarTEXCOORD7_;
    let _e25 = outvarTEXCOORD8_;
    let _e26 = outvarTEXCOORD9_;
    let _e27 = outvarTEXCOORD10_;
    return VertexOutput(_e16, _e17, _e18, _e19, _e20, _e21, _e22, _e23, _e24, _e25, _e26, _e27);
}
