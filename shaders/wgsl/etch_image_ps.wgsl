// HLSL source SHA-256 c074296b8d82752560e9c4c4031ce13314a8890262bf1482696cfe0d240b9de1
struct ClipShapeGpu {
    bounds: vec4<f32>,
    radii: vec4<f32>,
    meta_: vec4<u32>,
    mask_params: vec4<f32>,
}

struct typeStructuredBufferClipShapeGpu {
    member: array<ClipShapeGpu>,
}

@group(2) @binding(0)
var g_tex0_: texture_2d<f32>;
@group(2) @binding(1)
var g_smp0_: sampler;
@group(2) @binding(2)
var g_tex1_: texture_2d<f32>;
@group(2) @binding(3)
var g_smp1_: sampler;
@group(2) @binding(4)
var g_tex2_: texture_2d<f32>;
@group(2) @binding(5)
var g_smp2_: sampler;
@group(2) @binding(6)
var g_tex3_: texture_2d<f32>;
@group(2) @binding(7)
var g_smp3_: sampler;
@group(2) @binding(8)
var g_tex4_: texture_2d<f32>;
@group(2) @binding(9)
var g_smp4_: sampler;
@group(2) @binding(10)
var g_tex5_: texture_2d<f32>;
@group(2) @binding(11)
var g_smp5_: sampler;
@group(2) @binding(12)
var g_tex6_: texture_2d<f32>;
@group(2) @binding(13)
var g_smp6_: sampler;
@group(2) @binding(14)
var g_tex7_: texture_2d<f32>;
@group(2) @binding(15)
var g_smp7_: sampler;
@group(2) @binding(16)
var g_tex8_: texture_2d<f32>;
@group(2) @binding(17)
var g_smp8_: sampler;
@group(2) @binding(18)
var g_mask_tex: texture_2d<f32>;
@group(2) @binding(19)
var g_mask_smp: sampler;
@group(2) @binding(20)
var<storage> g_clip_shapes: typeStructuredBufferClipShapeGpu;
var<private> invarTEXCOORD0_1: vec2<f32>;
var<private> invarTEXCOORD1_1: vec4<f32>;
var<private> invarTEXCOORD2_1: vec4<f32>;
var<private> invarTEXCOORD3_1: vec4<f32>;
var<private> invarTEXCOORD4_1: vec4<f32>;
var<private> invarTEXCOORD5_1: vec4<f32>;
var<private> invarTEXCOORD6_1: vec4<f32>;
var<private> invarTEXCOORD7_1: vec4<f32>;
var<private> invarTEXCOORD8_1: vec4<u32>;
var<private> invarTEXCOORD9_1: vec2<u32>;
var<private> outvarSV_Target0_: vec4<f32>;

fn ps_main_1() {
    var phi_169_: bool;
    var phi_185_: vec2<f32>;
    var phi_193_: f32;
    var phi_206_: bool;
    var phi_222_: f32;
    var phi_239_: f32;
    var phi_245_: f32;
    var phi_249_: f32;
    var phi_252_: f32;
    var phi_254_: u32;
    var phi_292_: vec2<f32>;
    var phi_300_: f32;
    var phi_313_: bool;
    var phi_329_: f32;
    var phi_346_: f32;
    var phi_352_: f32;
    var phi_377_: f32;
    var phi_391_: f32;
    var phi_415_: f32;
    var phi_429_: f32;
    var phi_453_: f32;
    var phi_467_: f32;
    var phi_491_: f32;
    var phi_505_: f32;
    var phi_515_: f32;
    var phi_527_: f32;
    var phi_537_: f32;
    var phi_549_: f32;
    var phi_573_: f32;
    var phi_587_: f32;
    var phi_611_: f32;
    var phi_625_: f32;
    var phi_649_: f32;
    var phi_663_: f32;
    var phi_687_: f32;
    var phi_701_: f32;
    var phi_729_: f32;
    var phi_755_: f32;
    var phi_769_: f32;
    var phi_770_: f32;
    var phi_774_: f32;
    var phi_250_: f32;
    var phi_253_: f32;
    var local: f32;
    var local_1: f32;
    var phi_784_: bool;
    var phi_799_: f32;
    var phi_889_: vec4<f32>;
    var phi_901_: vec2<f32>;
    var phi_909_: f32;
    var phi_922_: bool;
    var phi_938_: f32;
    var phi_955_: f32;
    var phi_973_: f32;
    var phi_1013_: vec4<f32>;
    var phi_1088_: vec4<f32>;
    var phi_1121_: vec4<f32>;
    var phi_1122_: vec4<f32>;
    var phi_1123_: f32;
    var phi_1155_: f32;
    var phi_1165_: f32;
    var phi_1175_: f32;
    var phi_1192_: vec4<f32>;
    var phi_1213_: f32;
    var phi_1224_: f32;
    var phi_1235_: f32;
    var phi_1240_: vec4<f32>;
    var phi_1252_: vec2<f32>;
    var phi_1260_: f32;
    var phi_1273_: bool;
    var phi_1289_: f32;
    var phi_1306_: f32;
    var phi_1324_: f32;
    var phi_1412_: vec4<f32>;
    var phi_1479_: vec4<f32>;
    var phi_1496_: vec2<f32>;
    var phi_1504_: f32;
    var phi_1517_: bool;
    var phi_1533_: f32;
    var phi_1550_: f32;
    var phi_1561_: vec4<f32>;
    var phi_1562_: vec4<f32>;
    var phi_1563_: vec4<f32>;
    var phi_1571_: bool;
    var phi_1589_: f32;
    var phi_1600_: f32;
    var phi_1611_: f32;
    var phi_1615_: vec4<f32>;
    var phi_1616_: vec4<f32>;
    var local_2: f32;
    var local_3: f32;
    var local_4: u32;

    let _e101 = invarTEXCOORD0_1;
    let _e102 = invarTEXCOORD1_1;
    let _e103 = invarTEXCOORD2_1;
    let _e104 = invarTEXCOORD3_1;
    let _e105 = invarTEXCOORD4_1;
    let _e106 = invarTEXCOORD5_1;
    let _e107 = invarTEXCOORD6_1;
    switch bitcast<i32>(0u) {
        default: {
            let _e110 = invarTEXCOORD8_1[0i];
            let _e112 = invarTEXCOORD8_1[1i];
            let _e114 = invarTEXCOORD8_1[2i];
            let _e116 = invarTEXCOORD8_1[3i];
            let _e117 = bitcast<f32>(_e116);
            let _e121 = invarTEXCOORD9_1[0i];
            let _e122 = _e103.zw;
            let _e123 = _e103.xy;
            let _e126 = (max((_e122 - _e123), vec2<f32>(0f, 0f)) * 0.5f);
            let _e129 = (_e101 - ((_e123 + _e122) * 0.5f));
            phi_169_ = false;
            if ((_e112 & 4u) != 0u) {
                phi_169_ = (_e117 != 0f);
            }
            let _e132 = phi_169_;
            if _e132 {
                let _e134 = vec4(abs(_e117));
                switch bitcast<i32>(0u) {
                    default: {
                        if (_e129.x > 0f) {
                            phi_185_ = _e134.zy;
                        } else {
                            phi_185_ = _e134.wx;
                        }
                        let _e142 = phi_185_;
                        if (_e129.y > 0f) {
                            phi_193_ = _e142.x;
                        } else {
                            phi_193_ = _e142.y;
                        }
                        let _e148 = phi_193_;
                        let _e153 = max(min(_e148, min(_e126.x, _e126.y)), 0f);
                        let _e157 = ((abs(_e129) - _e126) + vec2(_e153));
                        phi_206_ = false;
                        if (_e117 < 0f) {
                            phi_206_ = (_e153 > 0f);
                        }
                        let _e160 = phi_206_;
                        if _e160 {
                            let _e161 = max(_e157, vec2<f32>(0f, 0f));
                            let _e162 = (_e161 * _e161);
                            let _e164 = sqrt(length(_e162));
                            if (_e164 > 0.0001f) {
                                phi_222_ = (length((_e162 * _e161)) / ((_e164 * _e164) * _e164));
                            } else {
                                phi_222_ = 1f;
                            }
                            let _e172 = phi_222_;
                            phi_239_ = (((min(max(_e157.x, _e157.y), 0f) + _e164) - _e153) / max(_e172, 0.0001f));
                            break;
                        }
                        phi_239_ = ((min(max(_e157.x, _e157.y), 0f) + length(max(_e157, vec2<f32>(0f, 0f)))) - _e153);
                        break;
                    }
                }
                let _e190 = phi_239_;
                phi_245_ = _e190;
            } else {
                let _e192 = (abs(_e129) - _e126);
                phi_245_ = max(_e192.x, _e192.y);
            }
            let _e197 = phi_245_;
            phi_249_ = 1f;
            phi_252_ = clamp((0.5f - _e197), 0f, 1f);
            phi_254_ = _e121;
            loop {
                let _e201 = phi_249_;
                let _e203 = phi_252_;
                let _e205 = phi_254_;
                local = _e203;
                local_1 = _e201;
                if (_e205 != 0u) {
                    let _e210 = g_clip_shapes.member[_e205].bounds;
                    let _e214 = g_clip_shapes.member[_e205].radii;
                    let _e218 = g_clip_shapes.member[_e205].meta_;
                    let _e222 = g_clip_shapes.member[_e205].mask_params;
                    let _e226 = ((_e218.y >> bitcast<u32>(1u)) & 7u);
                    let _e228 = ((_e218.y & 16u) != 0u);
                    if (_e226 == 0u) {
                        let _e231 = (_e210.zw * 0.5f);
                        let _e234 = ((_e101 - _e210.xy) - _e231);
                        switch bitcast<i32>(0u) {
                            default: {
                                if (_e234.x > 0f) {
                                    phi_292_ = _e214.zy;
                                } else {
                                    phi_292_ = _e214.wx;
                                }
                                let _e243 = phi_292_;
                                if (_e234.y > 0f) {
                                    phi_300_ = _e243.x;
                                } else {
                                    phi_300_ = _e243.y;
                                }
                                let _e249 = phi_300_;
                                let _e254 = max(min(_e249, min(_e231.x, _e231.y)), 0f);
                                let _e258 = ((abs(_e234) - _e231) + vec2(_e254));
                                phi_313_ = false;
                                if ((_e218.y & 1u) != 0u) {
                                    phi_313_ = (_e254 > 0f);
                                }
                                let _e261 = phi_313_;
                                if _e261 {
                                    let _e262 = max(_e258, vec2<f32>(0f, 0f));
                                    let _e263 = (_e262 * _e262);
                                    let _e265 = sqrt(length(_e263));
                                    if (_e265 > 0.0001f) {
                                        phi_329_ = (length((_e263 * _e262)) / ((_e265 * _e265) * _e265));
                                    } else {
                                        phi_329_ = 1f;
                                    }
                                    let _e273 = phi_329_;
                                    phi_346_ = (((min(max(_e258.x, _e258.y), 0f) + _e265) - _e254) / max(_e273, 0.0001f));
                                    break;
                                }
                                phi_346_ = ((min(max(_e258.x, _e258.y), 0f) + length(max(_e258, vec2<f32>(0f, 0f)))) - _e254);
                                break;
                            }
                        }
                        let _e291 = phi_346_;
                        let _e293 = clamp((0.5f - _e291), 0f, 1f);
                        phi_352_ = _e293;
                        if _e228 {
                            phi_352_ = (1f - _e293);
                        }
                        let _e296 = phi_352_;
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e303 = ((_e218.z & 32768u) << bitcast<u32>(16u));
                                let _e306 = (((_e218.z & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e307 = (_e218.z & 1023u);
                                if (_e306 == 0u) {
                                    if (_e307 == 0u) {
                                        phi_391_ = bitcast<f32>(_e303);
                                        break;
                                    }
                                    let _e311 = f32(_e307);
                                    if (_e303 != 0u) {
                                        phi_377_ = (_e311 * -0.000000059604645f);
                                    } else {
                                        phi_377_ = (_e311 * 0.000000059604645f);
                                    }
                                    let _e316 = phi_377_;
                                    phi_391_ = _e316;
                                    break;
                                }
                                if (_e306 == 31u) {
                                    phi_391_ = bitcast<f32>(((_e303 | 2139095040u) | (_e307 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_391_ = bitcast<f32>(((_e303 | ((_e306 + 112u) << bitcast<u32>(23u))) | (_e307 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e332 = phi_391_;
                        let _e334 = (_e218.z >> bitcast<u32>(16u));
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e339 = ((_e334 & 32768u) << bitcast<u32>(16u));
                                let _e342 = (((_e334 & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e343 = (_e334 & 1023u);
                                if (_e342 == 0u) {
                                    if (_e343 == 0u) {
                                        phi_429_ = bitcast<f32>(_e339);
                                        break;
                                    }
                                    let _e347 = f32(_e343);
                                    if (_e339 != 0u) {
                                        phi_415_ = (_e347 * -0.000000059604645f);
                                    } else {
                                        phi_415_ = (_e347 * 0.000000059604645f);
                                    }
                                    let _e352 = phi_415_;
                                    phi_429_ = _e352;
                                    break;
                                }
                                if (_e342 == 31u) {
                                    phi_429_ = bitcast<f32>(((_e339 | 2139095040u) | (_e343 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_429_ = bitcast<f32>(((_e339 | ((_e342 + 112u) << bitcast<u32>(23u))) | (_e343 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e368 = phi_429_;
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e374 = ((_e218.w & 32768u) << bitcast<u32>(16u));
                                let _e377 = (((_e218.w & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e378 = (_e218.w & 1023u);
                                if (_e377 == 0u) {
                                    if (_e378 == 0u) {
                                        phi_467_ = bitcast<f32>(_e374);
                                        break;
                                    }
                                    let _e382 = f32(_e378);
                                    if (_e374 != 0u) {
                                        phi_453_ = (_e382 * -0.000000059604645f);
                                    } else {
                                        phi_453_ = (_e382 * 0.000000059604645f);
                                    }
                                    let _e387 = phi_453_;
                                    phi_467_ = _e387;
                                    break;
                                }
                                if (_e377 == 31u) {
                                    phi_467_ = bitcast<f32>(((_e374 | 2139095040u) | (_e378 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_467_ = bitcast<f32>(((_e374 | ((_e377 + 112u) << bitcast<u32>(23u))) | (_e378 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e403 = phi_467_;
                        let _e405 = (_e218.w >> bitcast<u32>(16u));
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e410 = ((_e405 & 32768u) << bitcast<u32>(16u));
                                let _e413 = (((_e405 & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e414 = (_e405 & 1023u);
                                if (_e413 == 0u) {
                                    if (_e414 == 0u) {
                                        phi_505_ = bitcast<f32>(_e410);
                                        break;
                                    }
                                    let _e418 = f32(_e414);
                                    if (_e410 != 0u) {
                                        phi_491_ = (_e418 * -0.000000059604645f);
                                    } else {
                                        phi_491_ = (_e418 * 0.000000059604645f);
                                    }
                                    let _e423 = phi_491_;
                                    phi_505_ = _e423;
                                    break;
                                }
                                if (_e413 == 31u) {
                                    phi_505_ = bitcast<f32>(((_e410 | 2139095040u) | (_e414 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_505_ = bitcast<f32>(((_e410 | ((_e413 + 112u) << bitcast<u32>(23u))) | (_e414 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e439 = phi_505_;
                        phi_515_ = _e201;
                        if (_e332 > 0f) {
                            let _e442 = invarTEXCOORD0_1[1i];
                            phi_515_ = (_e201 * smoothstep(0f, _e332, (_e442 - _e210.y)));
                        }
                        let _e448 = phi_515_;
                        phi_527_ = _e448;
                        if (_e368 > 0f) {
                            let _e454 = invarTEXCOORD0_1[1i];
                            phi_527_ = (_e448 * smoothstep(0f, _e368, ((_e210.y + _e210.w) - _e454)));
                        }
                        let _e459 = phi_527_;
                        phi_537_ = _e459;
                        if (_e403 > 0f) {
                            let _e462 = invarTEXCOORD0_1[0i];
                            phi_537_ = (_e459 * smoothstep(0f, _e403, (_e462 - _e210.x)));
                        }
                        let _e468 = phi_537_;
                        phi_549_ = _e468;
                        if (_e439 > 0f) {
                            let _e474 = invarTEXCOORD0_1[0i];
                            phi_549_ = (_e468 * smoothstep(0f, _e439, ((_e210.x + _e210.z) - _e474)));
                        }
                        let _e479 = phi_549_;
                        phi_250_ = _e479;
                        phi_253_ = min(_e203, _e296);
                    } else {
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e485 = ((_e218.z & 32768u) << bitcast<u32>(16u));
                                let _e488 = (((_e218.z & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e489 = (_e218.z & 1023u);
                                if (_e488 == 0u) {
                                    if (_e489 == 0u) {
                                        phi_587_ = bitcast<f32>(_e485);
                                        break;
                                    }
                                    let _e493 = f32(_e489);
                                    if (_e485 != 0u) {
                                        phi_573_ = (_e493 * -0.000000059604645f);
                                    } else {
                                        phi_573_ = (_e493 * 0.000000059604645f);
                                    }
                                    let _e498 = phi_573_;
                                    phi_587_ = _e498;
                                    break;
                                }
                                if (_e488 == 31u) {
                                    phi_587_ = bitcast<f32>(((_e485 | 2139095040u) | (_e489 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_587_ = bitcast<f32>(((_e485 | ((_e488 + 112u) << bitcast<u32>(23u))) | (_e489 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e514 = phi_587_;
                        let _e516 = (_e218.z >> bitcast<u32>(16u));
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e521 = ((_e516 & 32768u) << bitcast<u32>(16u));
                                let _e524 = (((_e516 & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e525 = (_e516 & 1023u);
                                if (_e524 == 0u) {
                                    if (_e525 == 0u) {
                                        phi_625_ = bitcast<f32>(_e521);
                                        break;
                                    }
                                    let _e529 = f32(_e525);
                                    if (_e521 != 0u) {
                                        phi_611_ = (_e529 * -0.000000059604645f);
                                    } else {
                                        phi_611_ = (_e529 * 0.000000059604645f);
                                    }
                                    let _e534 = phi_611_;
                                    phi_625_ = _e534;
                                    break;
                                }
                                if (_e524 == 31u) {
                                    phi_625_ = bitcast<f32>(((_e521 | 2139095040u) | (_e525 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_625_ = bitcast<f32>(((_e521 | ((_e524 + 112u) << bitcast<u32>(23u))) | (_e525 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e550 = phi_625_;
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e556 = ((_e218.w & 32768u) << bitcast<u32>(16u));
                                let _e559 = (((_e218.w & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e560 = (_e218.w & 1023u);
                                if (_e559 == 0u) {
                                    if (_e560 == 0u) {
                                        phi_663_ = bitcast<f32>(_e556);
                                        break;
                                    }
                                    let _e564 = f32(_e560);
                                    if (_e556 != 0u) {
                                        phi_649_ = (_e564 * -0.000000059604645f);
                                    } else {
                                        phi_649_ = (_e564 * 0.000000059604645f);
                                    }
                                    let _e569 = phi_649_;
                                    phi_663_ = _e569;
                                    break;
                                }
                                if (_e559 == 31u) {
                                    phi_663_ = bitcast<f32>(((_e556 | 2139095040u) | (_e560 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_663_ = bitcast<f32>(((_e556 | ((_e559 + 112u) << bitcast<u32>(23u))) | (_e560 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e585 = phi_663_;
                        let _e587 = (_e218.w >> bitcast<u32>(16u));
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e592 = ((_e587 & 32768u) << bitcast<u32>(16u));
                                let _e595 = (((_e587 & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e596 = (_e587 & 1023u);
                                if (_e595 == 0u) {
                                    if (_e596 == 0u) {
                                        phi_701_ = bitcast<f32>(_e592);
                                        break;
                                    }
                                    let _e600 = f32(_e596);
                                    if (_e592 != 0u) {
                                        phi_687_ = (_e600 * -0.000000059604645f);
                                    } else {
                                        phi_687_ = (_e600 * 0.000000059604645f);
                                    }
                                    let _e605 = phi_687_;
                                    phi_701_ = _e605;
                                    break;
                                }
                                if (_e595 == 31u) {
                                    phi_701_ = bitcast<f32>(((_e592 | 2139095040u) | (_e596 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_701_ = bitcast<f32>(((_e592 | ((_e595 + 112u) << bitcast<u32>(23u))) | (_e596 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e621 = phi_701_;
                        if (_e226 == 1u) {
                            let _e629 = clamp(((dot(_e101, _e222.xy) - _e222.z) * _e222.w), 0f, 1f);
                            switch bitcast<i32>(0u) {
                                default: {
                                    let _e631 = (_e621 - _e585);
                                    if (abs(_e631) > 0.00001f) {
                                        let _e636 = clamp(((_e629 - _e585) / _e631), 0f, 1f);
                                        phi_729_ = ((_e636 * _e636) * (3f - (2f * _e636)));
                                        break;
                                    }
                                    phi_729_ = select(0f, 1f, (_e629 >= _e585));
                                    break;
                                }
                            }
                            let _e644 = phi_729_;
                            phi_770_ = _e644;
                        } else {
                            if (_e226 == 2u) {
                                let _e650 = length(((_e101 - _e222.xy) * _e222.zw));
                                switch bitcast<i32>(0u) {
                                    default: {
                                        let _e652 = (_e621 - _e585);
                                        if (abs(_e652) > 0.00001f) {
                                            let _e657 = clamp(((_e650 - _e585) / _e652), 0f, 1f);
                                            phi_755_ = ((_e657 * _e657) * (3f - (2f * _e657)));
                                            break;
                                        }
                                        phi_755_ = select(0f, 1f, (_e650 >= _e585));
                                        break;
                                    }
                                }
                                let _e665 = phi_755_;
                                phi_769_ = _e665;
                            } else {
                                let _e675 = textureSampleLevel(g_mask_tex, g_mask_smp, mix(_e222.xy, _e222.zw, clamp(((_e101 - _e210.xy) / max(_e210.zw, vec2<f32>(0.0001f, 0.0001f))), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f))), 0f);
                                phi_769_ = (1f - _e675.w);
                            }
                            let _e679 = phi_769_;
                            phi_770_ = _e679;
                        }
                        let _e681 = phi_770_;
                        phi_774_ = _e681;
                        if _e228 {
                            phi_774_ = (1f - _e681);
                        }
                        let _e684 = phi_774_;
                        phi_250_ = (_e201 * clamp(mix(_e514, _e550, _e684), 0f, 1f));
                        phi_253_ = _e203;
                    }
                    let _e689 = phi_250_;
                    let _e691 = phi_253_;
                    local_2 = _e689;
                    local_3 = _e691;
                    local_4 = _e218.x;
                    continue;
                } else {
                    break;
                }
                continuing {
                    let _e1327 = local_2;
                    phi_249_ = _e1327;
                    let _e1330 = local_3;
                    phi_252_ = _e1330;
                    let _e1333 = local_4;
                    phi_254_ = _e1333;
                }
            }
            let _e694 = local;
            let _e696 = local_1;
            let _e697 = (_e694 * _e696);
            let _e698 = (_e110 == 3u);
            phi_784_ = false;
            if _e698 {
                phi_784_ = ((_e112 & 32u) != 0u);
            }
            let _e702 = phi_784_;
            phi_799_ = _e697;
            if _e702 {
                let _e704 = invarTEXCOORD0_1[0i];
                let _e706 = invarTEXCOORD7_1[0i];
                let _e709 = invarTEXCOORD7_1[1i];
                phi_799_ = (_e697 * clamp((0.5f + min((_e704 - _e706), (_e709 - _e704))), 0f, 1f));
            }
            let _e716 = phi_799_;
            if (_e716 <= 0f) {
                phi_1616_ = vec4<f32>(0f, 0f, 0f, 0f);
                break;
            }
            let _e719 = max(_e102.zw, vec2<f32>(0.0001f, 0.0001f));
            let _e720 = (_e719 * 0.5f);
            let _e721 = _e102.xy;
            let _e723 = (_e101 - (_e721 + _e720));
            if _e698 {
                let _e727 = _e107.xy;
                let _e728 = _e107.zw;
                let _e729 = mix(_e727, _e728, clamp(((_e101 - _e721) / _e719), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f)));
                let _e730 = (_e728 - _e727);
                let _e734 = vec2<f32>((_e730.x / _e719.x), 0f);
                let _e738 = vec2<f32>(0f, (_e730.y / _e719.y));
                switch bitcast<i32>(0u) {
                    default: {
                        if (_e114 == 1u) {
                            let _e741 = textureSampleGrad(g_tex1_, g_smp1_, _e729, _e734, _e738);
                            phi_889_ = _e741;
                            break;
                        }
                        if (_e114 == 2u) {
                            let _e743 = textureSampleGrad(g_tex2_, g_smp2_, _e729, _e734, _e738);
                            phi_889_ = _e743;
                            break;
                        }
                        if (_e114 == 3u) {
                            let _e745 = textureSampleGrad(g_tex3_, g_smp3_, _e729, _e734, _e738);
                            phi_889_ = _e745;
                            break;
                        }
                        if (_e114 == 4u) {
                            let _e747 = textureSampleGrad(g_tex4_, g_smp4_, _e729, _e734, _e738);
                            phi_889_ = _e747;
                            break;
                        }
                        if (_e114 == 5u) {
                            let _e749 = textureSampleGrad(g_tex5_, g_smp5_, _e729, _e734, _e738);
                            phi_889_ = _e749;
                            break;
                        }
                        if (_e114 == 6u) {
                            let _e751 = textureSampleGrad(g_tex6_, g_smp6_, _e729, _e734, _e738);
                            phi_889_ = _e751;
                            break;
                        }
                        if (_e114 == 7u) {
                            let _e753 = textureSampleGrad(g_tex7_, g_smp7_, _e729, _e734, _e738);
                            phi_889_ = _e753;
                            break;
                        }
                        if (_e114 == 8u) {
                            let _e755 = textureSampleGrad(g_tex8_, g_smp8_, _e729, _e734, _e738);
                            phi_889_ = _e755;
                            break;
                        }
                        let _e756 = textureSampleLevel(g_tex0_, g_smp0_, _e729, 0f);
                        phi_889_ = _e756;
                        break;
                    }
                }
                let _e758 = phi_889_;
                switch bitcast<i32>(0u) {
                    default: {
                        if (_e723.x > 0f) {
                            phi_901_ = _e104.zy;
                        } else {
                            phi_901_ = _e104.wx;
                        }
                        let _e767 = phi_901_;
                        if (_e723.y > 0f) {
                            phi_909_ = _e767.x;
                        } else {
                            phi_909_ = _e767.y;
                        }
                        let _e773 = phi_909_;
                        let _e778 = max(min(_e773, min(_e720.x, _e720.y)), 0f);
                        let _e782 = ((abs(_e723) - _e720) + vec2(_e778));
                        phi_922_ = false;
                        if ((_e112 & 1u) != 0u) {
                            phi_922_ = (_e778 > 0f);
                        }
                        let _e785 = phi_922_;
                        if _e785 {
                            let _e786 = max(_e782, vec2<f32>(0f, 0f));
                            let _e787 = (_e786 * _e786);
                            let _e789 = sqrt(length(_e787));
                            if (_e789 > 0.0001f) {
                                phi_938_ = (length((_e787 * _e786)) / ((_e789 * _e789) * _e789));
                            } else {
                                phi_938_ = 1f;
                            }
                            let _e797 = phi_938_;
                            phi_955_ = (((min(max(_e782.x, _e782.y), 0f) + _e789) - _e778) / max(_e797, 0.0001f));
                            break;
                        }
                        phi_955_ = ((min(max(_e782.x, _e782.y), 0f) + length(max(_e782, vec2<f32>(0f, 0f)))) - _e778);
                        break;
                    }
                }
                let _e815 = phi_955_;
                let _e817 = invarTEXCOORD7_1[2i];
                let _e819 = invarTEXCOORD7_1[3i];
                let _e821 = (1f / max(_e819, 0.5f));
                let _e824 = clamp((0.5f - (_e815 * _e821)), 0f, 1f);
                if (_e817 > 0f) {
                    phi_973_ = clamp((0.5f - ((_e815 + _e817) * _e821)), 0f, 1f);
                } else {
                    phi_973_ = _e824;
                }
                let _e831 = phi_973_;
                let _e833 = max((_e824 - _e831), 0f);
                let _e839 = invarTEXCOORD5_1[3i];
                if ((_e112 & 8u) != 0u) {
                    let _e848 = invarTEXCOORD4_1[3i];
                    let _e849 = ((_e758.xyz * _e105.xyz) * _e848);
                    phi_1013_ = vec4<f32>(_e849.x, _e849.y, _e849.z, (_e758.w * _e848));
                } else {
                    let _e858 = invarTEXCOORD4_1[3i];
                    let _e859 = (_e758.w * _e858);
                    let _e863 = ((_e758.xyz * _e105.xyz) * _e859);
                    phi_1013_ = vec4<f32>(_e863.x, _e863.y, _e863.z, _e859);
                }
                let _e869 = phi_1013_;
                phi_1563_ = ((vec4<f32>(_e106.x, _e106.y, _e106.z, 1f) * (_e839 * _e833)) + (_e869 * (_e831 + (_e833 * (1f - _e839)))));
            } else {
                if (_e110 == 5u) {
                    let _e878 = clamp((_e101 * _e107.xy), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f));
                    switch bitcast<i32>(0u) {
                        default: {
                            if (_e114 == 1u) {
                                let _e881 = textureSampleLevel(g_tex1_, g_smp1_, _e878, 0f);
                                phi_1088_ = _e881;
                                break;
                            }
                            if (_e114 == 2u) {
                                let _e883 = textureSampleLevel(g_tex2_, g_smp2_, _e878, 0f);
                                phi_1088_ = _e883;
                                break;
                            }
                            if (_e114 == 3u) {
                                let _e885 = textureSampleLevel(g_tex3_, g_smp3_, _e878, 0f);
                                phi_1088_ = _e885;
                                break;
                            }
                            if (_e114 == 4u) {
                                let _e887 = textureSampleLevel(g_tex4_, g_smp4_, _e878, 0f);
                                phi_1088_ = _e887;
                                break;
                            }
                            if (_e114 == 5u) {
                                let _e889 = textureSampleLevel(g_tex5_, g_smp5_, _e878, 0f);
                                phi_1088_ = _e889;
                                break;
                            }
                            if (_e114 == 6u) {
                                let _e891 = textureSampleLevel(g_tex6_, g_smp6_, _e878, 0f);
                                phi_1088_ = _e891;
                                break;
                            }
                            if (_e114 == 7u) {
                                let _e893 = textureSampleLevel(g_tex7_, g_smp7_, _e878, 0f);
                                phi_1088_ = _e893;
                                break;
                            }
                            if (_e114 == 8u) {
                                let _e895 = textureSampleLevel(g_tex8_, g_smp8_, _e878, 0f);
                                phi_1088_ = _e895;
                                break;
                            }
                            let _e896 = textureSampleLevel(g_tex0_, g_smp0_, _e878, 0f);
                            phi_1088_ = _e896;
                            break;
                        }
                    }
                    let _e898 = phi_1088_;
                    let _e900 = invarTEXCOORD9_1[1i];
                    phi_1122_ = _e898;
                    phi_1123_ = 0f;
                    if ((_e900 >> bitcast<u32>(24u)) != 0u) {
                        phi_1121_ = _e898;
                        if (_e898.w > 0.0001f) {
                            let _e921 = (_e898.xyz / vec3(_e898.w));
                            let _e928 = (max((mix(vec3(dot(_e921, vec3<f32>(0.2126f, 0.7152f, 0.0722f))), _e921, vec3((f32((_e900 & 255u)) * 0.009803922f))) * (f32(((_e900 >> bitcast<u32>(8u)) & 255u)) * 0.007843138f)), vec3<f32>(0f, 0f, 0f)) * _e898.w);
                            phi_1121_ = vec4<f32>(_e928.x, _e928.y, _e928.z, _e898.w);
                        }
                        let _e935 = phi_1121_;
                        phi_1122_ = _e935;
                        phi_1123_ = (f32(((_e900 >> bitcast<u32>(16u)) & 255u)) * 0.00039215686f);
                    }
                    let _e937 = phi_1122_;
                    let _e939 = phi_1123_;
                    let _e942 = invarTEXCOORD4_1[3i];
                    let _e943 = (_e105.xyz * _e942);
                    let _e950 = (vec4<f32>(_e943.x, _e943.y, _e943.z, _e942) + (_e937 * (1f - _e942)));
                    phi_1240_ = _e950;
                    if (_e950.w > 0.0001f) {
                        let _e956 = clamp((_e950.xyz / vec3(_e950.w)), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                        if (_e956.x <= 0.0031308f) {
                            phi_1155_ = (_e956.x * 12.92f);
                        } else {
                            phi_1155_ = ((1.055f * pow(max(_e956.x, 0f), 0.41666666f)) - 0.055f);
                        }
                        let _e967 = phi_1155_;
                        if (_e956.y <= 0.0031308f) {
                            phi_1165_ = (_e956.y * 12.92f);
                        } else {
                            phi_1165_ = ((1.055f * pow(max(_e956.y, 0f), 0.41666666f)) - 0.055f);
                        }
                        let _e975 = phi_1165_;
                        if (_e956.z <= 0.0031308f) {
                            phi_1175_ = (_e956.z * 12.92f);
                        } else {
                            phi_1175_ = ((1.055f * pow(max(_e956.z, 0f), 0.41666666f)) - 0.055f);
                        }
                        let _e983 = phi_1175_;
                        let _e984 = vec4<f32>(_e967, _e975, _e983, 1f);
                        phi_1192_ = _e984;
                        if (_e939 > 0f) {
                            let _e996 = clamp((_e984.xyz + vec3(((fract((52.982918f * fract(dot((_e101 + vec2<f32>(17f, 31f)), vec2<f32>(0.06711056f, 0.00583715f))))) - 0.5f) * _e939))), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                            phi_1192_ = vec4<f32>(_e996.x, _e996.y, _e996.z, _e984.w);
                        }
                        let _e1003 = phi_1192_;
                        let _e1013 = clamp((_e1003.xyz + vec3(((fract((52.982918f * fract(dot(_e101, vec2<f32>(0.06711056f, 0.00583715f))))) - 0.5f) * 0.003921569f))), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                        if (_e1013.x <= 0.04045f) {
                            phi_1213_ = (_e1013.x * 0.07739938f);
                        } else {
                            phi_1213_ = pow(max(((_e1013.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                        }
                        let _e1022 = phi_1213_;
                        if (_e1013.y <= 0.04045f) {
                            phi_1224_ = (_e1013.y * 0.07739938f);
                        } else {
                            phi_1224_ = pow(max(((_e1013.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                        }
                        let _e1031 = phi_1224_;
                        if (_e1013.z <= 0.04045f) {
                            phi_1235_ = (_e1013.z * 0.07739938f);
                        } else {
                            phi_1235_ = pow(max(((_e1013.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                        }
                        let _e1040 = phi_1235_;
                        let _e1043 = (vec4<f32>(_e1022, _e1031, _e1040, f32()).xyz * _e950.w);
                        phi_1240_ = vec4<f32>(_e1043.x, _e1043.y, _e1043.z, _e950.w);
                    }
                    let _e1050 = phi_1240_;
                    switch bitcast<i32>(0u) {
                        default: {
                            if (_e723.x > 0f) {
                                phi_1252_ = _e104.zy;
                            } else {
                                phi_1252_ = _e104.wx;
                            }
                            let _e1059 = phi_1252_;
                            if (_e723.y > 0f) {
                                phi_1260_ = _e1059.x;
                            } else {
                                phi_1260_ = _e1059.y;
                            }
                            let _e1065 = phi_1260_;
                            let _e1070 = max(min(_e1065, min(_e720.x, _e720.y)), 0f);
                            let _e1074 = ((abs(_e723) - _e720) + vec2(_e1070));
                            phi_1273_ = false;
                            if ((_e112 & 32u) != 0u) {
                                phi_1273_ = (_e1070 > 0f);
                            }
                            let _e1077 = phi_1273_;
                            if _e1077 {
                                let _e1078 = max(_e1074, vec2<f32>(0f, 0f));
                                let _e1079 = (_e1078 * _e1078);
                                let _e1081 = sqrt(length(_e1079));
                                if (_e1081 > 0.0001f) {
                                    phi_1289_ = (length((_e1079 * _e1078)) / ((_e1081 * _e1081) * _e1081));
                                } else {
                                    phi_1289_ = 1f;
                                }
                                let _e1089 = phi_1289_;
                                phi_1306_ = (((min(max(_e1074.x, _e1074.y), 0f) + _e1081) - _e1070) / max(_e1089, 0.0001f));
                                break;
                            }
                            phi_1306_ = ((min(max(_e1074.x, _e1074.y), 0f) + length(max(_e1074, vec2<f32>(0f, 0f)))) - _e1070);
                            break;
                        }
                    }
                    let _e1107 = phi_1306_;
                    let _e1109 = invarTEXCOORD7_1[2i];
                    let _e1111 = invarTEXCOORD7_1[3i];
                    let _e1113 = (1f / max(_e1111, 0.5f));
                    let _e1116 = clamp((0.5f - (_e1107 * _e1113)), 0f, 1f);
                    if (_e1109 > 0f) {
                        phi_1324_ = clamp((0.5f - ((_e1107 + _e1109) * _e1113)), 0f, 1f);
                    } else {
                        phi_1324_ = _e1116;
                    }
                    let _e1123 = phi_1324_;
                    let _e1125 = max((_e1116 - _e1123), 0f);
                    let _e1131 = invarTEXCOORD5_1[3i];
                    let _e1135 = invarTEXCOORD6_1[2i];
                    phi_1562_ = ((vec4<f32>(_e106.x, _e106.y, _e106.z, 1f) * (_e1131 * _e1125)) + ((_e1050 * _e1135) * (_e1123 + (_e1125 * (1f - _e1131)))));
                } else {
                    if (_e110 == 14u) {
                        let _e1145 = clamp((_e101 * _e107.xy), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f));
                        switch bitcast<i32>(0u) {
                            default: {
                                if (_e114 == 1u) {
                                    let _e1148 = textureSampleLevel(g_tex1_, g_smp1_, _e1145, 0f);
                                    phi_1412_ = _e1148;
                                    break;
                                }
                                if (_e114 == 2u) {
                                    let _e1150 = textureSampleLevel(g_tex2_, g_smp2_, _e1145, 0f);
                                    phi_1412_ = _e1150;
                                    break;
                                }
                                if (_e114 == 3u) {
                                    let _e1152 = textureSampleLevel(g_tex3_, g_smp3_, _e1145, 0f);
                                    phi_1412_ = _e1152;
                                    break;
                                }
                                if (_e114 == 4u) {
                                    let _e1154 = textureSampleLevel(g_tex4_, g_smp4_, _e1145, 0f);
                                    phi_1412_ = _e1154;
                                    break;
                                }
                                if (_e114 == 5u) {
                                    let _e1156 = textureSampleLevel(g_tex5_, g_smp5_, _e1145, 0f);
                                    phi_1412_ = _e1156;
                                    break;
                                }
                                if (_e114 == 6u) {
                                    let _e1158 = textureSampleLevel(g_tex6_, g_smp6_, _e1145, 0f);
                                    phi_1412_ = _e1158;
                                    break;
                                }
                                if (_e114 == 7u) {
                                    let _e1160 = textureSampleLevel(g_tex7_, g_smp7_, _e1145, 0f);
                                    phi_1412_ = _e1160;
                                    break;
                                }
                                if (_e114 == 8u) {
                                    let _e1162 = textureSampleLevel(g_tex8_, g_smp8_, _e1145, 0f);
                                    phi_1412_ = _e1162;
                                    break;
                                }
                                let _e1163 = textureSampleLevel(g_tex0_, g_smp0_, _e1145, 0f);
                                phi_1412_ = _e1163;
                                break;
                            }
                        }
                        let _e1165 = phi_1412_;
                        let _e1167 = invarTEXCOORD6_1[3i];
                        let _e1169 = u32((_e1167 + 0.5f));
                        switch bitcast<i32>(0u) {
                            default: {
                                if (_e1169 == 1u) {
                                    let _e1172 = textureSampleLevel(g_tex1_, g_smp1_, _e1145, 0f);
                                    phi_1479_ = _e1172;
                                    break;
                                }
                                if (_e1169 == 2u) {
                                    let _e1174 = textureSampleLevel(g_tex2_, g_smp2_, _e1145, 0f);
                                    phi_1479_ = _e1174;
                                    break;
                                }
                                if (_e1169 == 3u) {
                                    let _e1176 = textureSampleLevel(g_tex3_, g_smp3_, _e1145, 0f);
                                    phi_1479_ = _e1176;
                                    break;
                                }
                                if (_e1169 == 4u) {
                                    let _e1178 = textureSampleLevel(g_tex4_, g_smp4_, _e1145, 0f);
                                    phi_1479_ = _e1178;
                                    break;
                                }
                                if (_e1169 == 5u) {
                                    let _e1180 = textureSampleLevel(g_tex5_, g_smp5_, _e1145, 0f);
                                    phi_1479_ = _e1180;
                                    break;
                                }
                                if (_e1169 == 6u) {
                                    let _e1182 = textureSampleLevel(g_tex6_, g_smp6_, _e1145, 0f);
                                    phi_1479_ = _e1182;
                                    break;
                                }
                                if (_e1169 == 7u) {
                                    let _e1184 = textureSampleLevel(g_tex7_, g_smp7_, _e1145, 0f);
                                    phi_1479_ = _e1184;
                                    break;
                                }
                                if (_e1169 == 8u) {
                                    let _e1186 = textureSampleLevel(g_tex8_, g_smp8_, _e1145, 0f);
                                    phi_1479_ = _e1186;
                                    break;
                                }
                                let _e1187 = textureSampleLevel(g_tex0_, g_smp0_, _e1145, 0f);
                                phi_1479_ = _e1187;
                                break;
                            }
                        }
                        let _e1189 = phi_1479_;
                        let _e1191 = invarTEXCOORD6_1[2i];
                        phi_1561_ = mix(_e1165, _e1189, vec4(clamp(_e1191, 0f, 1f)));
                    } else {
                        switch bitcast<i32>(0u) {
                            default: {
                                if (_e723.x > 0f) {
                                    phi_1496_ = _e104.zy;
                                } else {
                                    phi_1496_ = _e104.wx;
                                }
                                let _e1203 = phi_1496_;
                                if (_e723.y > 0f) {
                                    phi_1504_ = _e1203.x;
                                } else {
                                    phi_1504_ = _e1203.y;
                                }
                                let _e1209 = phi_1504_;
                                let _e1214 = max(min(_e1209, min(_e720.x, _e720.y)), 0f);
                                let _e1218 = ((abs(_e723) - _e720) + vec2(_e1214));
                                phi_1517_ = false;
                                if ((_e112 & 32u) != 0u) {
                                    phi_1517_ = (_e1214 > 0f);
                                }
                                let _e1221 = phi_1517_;
                                if _e1221 {
                                    let _e1222 = max(_e1218, vec2<f32>(0f, 0f));
                                    let _e1223 = (_e1222 * _e1222);
                                    let _e1225 = sqrt(length(_e1223));
                                    if (_e1225 > 0.0001f) {
                                        phi_1533_ = (length((_e1223 * _e1222)) / ((_e1225 * _e1225) * _e1225));
                                    } else {
                                        phi_1533_ = 1f;
                                    }
                                    let _e1233 = phi_1533_;
                                    phi_1550_ = (((min(max(_e1218.x, _e1218.y), 0f) + _e1225) - _e1214) / max(_e1233, 0.0001f));
                                    break;
                                }
                                phi_1550_ = ((min(max(_e1218.x, _e1218.y), 0f) + length(max(_e1218, vec2<f32>(0f, 0f)))) - _e1214);
                                break;
                            }
                        }
                        let _e1251 = phi_1550_;
                        let _e1253 = invarTEXCOORD7_1[3i];
                        let _e1259 = invarTEXCOORD4_1[3i];
                        phi_1561_ = vec4<f32>(0f, 0f, 0f, (clamp((0.5f - (_e1251 / max(_e1253, 0.5f))), 0f, 1f) * _e1259));
                    }
                    let _e1263 = phi_1561_;
                    phi_1562_ = _e1263;
                }
                let _e1265 = phi_1562_;
                phi_1563_ = _e1265;
            }
            let _e1267 = phi_1563_;
            let _e1268 = (_e1267 * _e716);
            phi_1571_ = false;
            if ((_e112 & 2147483648u) != 0u) {
                phi_1571_ = (_e1268.w > 0.00001f);
            }
            let _e1274 = phi_1571_;
            phi_1615_ = _e1268;
            if _e1274 {
                let _e1279 = clamp((_e1268.xyz / vec3(_e1268.w)), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                if (_e1279.x <= 0.0031308f) {
                    phi_1589_ = (_e1279.x * 12.92f);
                } else {
                    phi_1589_ = ((1.055f * pow(max(_e1279.x, 0f), 0.41666666f)) - 0.055f);
                }
                let _e1288 = phi_1589_;
                if (_e1279.y <= 0.0031308f) {
                    phi_1600_ = (_e1279.y * 12.92f);
                } else {
                    phi_1600_ = ((1.055f * pow(max(_e1279.y, 0f), 0.41666666f)) - 0.055f);
                }
                let _e1297 = phi_1600_;
                if (_e1279.z <= 0.0031308f) {
                    phi_1611_ = (_e1279.z * 12.92f);
                } else {
                    phi_1611_ = ((1.055f * pow(max(_e1279.z, 0f), 0.41666666f)) - 0.055f);
                }
                let _e1306 = phi_1611_;
                let _e1308 = (vec3<f32>(_e1288, _e1297, _e1306) * _e1268.w);
                phi_1615_ = vec4<f32>(_e1308.x, _e1308.y, _e1308.z, _e1268.w);
            }
            let _e1315 = phi_1615_;
            phi_1616_ = _e1315;
            break;
        }
    }
    let _e1317 = phi_1616_;
    outvarSV_Target0_ = _e1317;
    return;
}

@fragment
fn ps_main(@location(0) invarTEXCOORD0_: vec2<f32>, @location(1) @interpolate(flat) invarTEXCOORD1_: vec4<f32>, @location(2) @interpolate(flat) invarTEXCOORD2_: vec4<f32>, @location(3) @interpolate(flat) invarTEXCOORD3_: vec4<f32>, @location(4) @interpolate(flat) invarTEXCOORD4_: vec4<f32>, @location(5) @interpolate(flat) invarTEXCOORD5_: vec4<f32>, @location(6) @interpolate(flat) invarTEXCOORD6_: vec4<f32>, @location(7) @interpolate(flat) invarTEXCOORD7_: vec4<f32>, @location(8) @interpolate(flat) invarTEXCOORD8_: vec4<u32>, @location(9) @interpolate(flat) invarTEXCOORD9_: vec2<u32>) -> @location(0) vec4<f32> {
    invarTEXCOORD0_1 = invarTEXCOORD0_;
    invarTEXCOORD1_1 = invarTEXCOORD1_;
    invarTEXCOORD2_1 = invarTEXCOORD2_;
    invarTEXCOORD3_1 = invarTEXCOORD3_;
    invarTEXCOORD4_1 = invarTEXCOORD4_;
    invarTEXCOORD5_1 = invarTEXCOORD5_;
    invarTEXCOORD6_1 = invarTEXCOORD6_;
    invarTEXCOORD7_1 = invarTEXCOORD7_;
    invarTEXCOORD8_1 = invarTEXCOORD8_;
    invarTEXCOORD9_1 = invarTEXCOORD9_;
    ps_main_1();
    let _e21 = outvarSV_Target0_;
    return _e21;
}
