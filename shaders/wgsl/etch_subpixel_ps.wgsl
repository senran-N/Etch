// HLSL source SHA-256 d751674135649dd505793df0cdf22424c5891ca9e7d02e351488f72628b16afa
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
var g_subpixel_atlas: texture_2d<f32>;
@group(2) @binding(1)
var g_subpixel_smp: sampler;
@group(2) @binding(2)
var g_mask_tex: texture_2d<f32>;
@group(2) @binding(3)
var g_mask_smp: sampler;
@group(2) @binding(4)
var<storage> g_clip_shapes: typeStructuredBufferClipShapeGpu;
var<private> invarTEXCOORD0_1: vec2<f32>;
var<private> invarTEXCOORD1_1: vec2<f32>;
var<private> invarTEXCOORD2_1: vec4<f32>;
var<private> invarTEXCOORD3_1: vec4<f32>;
var<private> invarTEXCOORD4_1: vec4<u32>;
var<private> invarTEXCOORD5_1: vec4<f32>;
var<private> invarTEXCOORD6_1: vec4<f32>;
var<private> invarTEXCOORD7_1: vec4<f32>;
var<private> outvarSV_Target0_: vec4<f32>;

fn ps_main_1() {
    var phi_131_: bool;
    var phi_147_: vec2<f32>;
    var phi_155_: f32;
    var phi_168_: bool;
    var phi_184_: f32;
    var phi_201_: f32;
    var phi_207_: f32;
    var phi_211_: f32;
    var phi_214_: f32;
    var phi_216_: u32;
    var phi_254_: vec2<f32>;
    var phi_262_: f32;
    var phi_275_: bool;
    var phi_291_: f32;
    var phi_308_: f32;
    var phi_314_: f32;
    var phi_339_: f32;
    var phi_353_: f32;
    var phi_377_: f32;
    var phi_391_: f32;
    var phi_415_: f32;
    var phi_429_: f32;
    var phi_453_: f32;
    var phi_467_: f32;
    var phi_477_: f32;
    var phi_489_: f32;
    var phi_499_: f32;
    var phi_511_: f32;
    var phi_535_: f32;
    var phi_549_: f32;
    var phi_573_: f32;
    var phi_587_: f32;
    var phi_611_: f32;
    var phi_625_: f32;
    var phi_649_: f32;
    var phi_663_: f32;
    var phi_691_: f32;
    var phi_717_: f32;
    var phi_731_: f32;
    var phi_732_: f32;
    var phi_736_: f32;
    var phi_212_: f32;
    var phi_215_: f32;
    var local: f32;
    var local_1: f32;
    var phi_757_: f32;
    var phi_776_: f32;
    var phi_801_: vec4<f32>;
    var phi_802_: f32;
    var phi_808_: bool;
    var phi_822_: f32;
    var phi_844_: f32;
    var phi_855_: f32;
    var phi_866_: f32;
    var phi_869_: vec3<f32>;
    var phi_895_: vec4<f32>;
    var phi_901_: vec4<f32>;
    var local_2: f32;
    var local_3: f32;
    var local_4: u32;

    let _e71 = invarTEXCOORD0_1;
    let _e72 = invarTEXCOORD1_1;
    let _e73 = invarTEXCOORD2_1;
    let _e74 = invarTEXCOORD5_1;
    let _e75 = invarTEXCOORD6_1;
    switch bitcast<i32>(0u) {
        default: {
            let _e78 = invarTEXCOORD4_1[0i];
            let _e80 = invarTEXCOORD4_1[2i];
            let _e81 = bitcast<f32>(_e80);
            let _e85 = invarTEXCOORD4_1[1i];
            let _e86 = _e73.zw;
            let _e87 = _e73.xy;
            let _e90 = (max((_e86 - _e87), vec2<f32>(0f, 0f)) * 0.5f);
            let _e93 = (_e71 - ((_e87 + _e86) * 0.5f));
            phi_131_ = false;
            if ((_e78 & 4u) != 0u) {
                phi_131_ = (_e81 != 0f);
            }
            let _e96 = phi_131_;
            if _e96 {
                let _e98 = vec4(abs(_e81));
                switch bitcast<i32>(0u) {
                    default: {
                        if (_e93.x > 0f) {
                            phi_147_ = _e98.zy;
                        } else {
                            phi_147_ = _e98.wx;
                        }
                        let _e106 = phi_147_;
                        if (_e93.y > 0f) {
                            phi_155_ = _e106.x;
                        } else {
                            phi_155_ = _e106.y;
                        }
                        let _e112 = phi_155_;
                        let _e117 = max(min(_e112, min(_e90.x, _e90.y)), 0f);
                        let _e121 = ((abs(_e93) - _e90) + vec2(_e117));
                        phi_168_ = false;
                        if (_e81 < 0f) {
                            phi_168_ = (_e117 > 0f);
                        }
                        let _e124 = phi_168_;
                        if _e124 {
                            let _e125 = max(_e121, vec2<f32>(0f, 0f));
                            let _e126 = (_e125 * _e125);
                            let _e128 = sqrt(length(_e126));
                            if (_e128 > 0.0001f) {
                                phi_184_ = (length((_e126 * _e125)) / ((_e128 * _e128) * _e128));
                            } else {
                                phi_184_ = 1f;
                            }
                            let _e136 = phi_184_;
                            phi_201_ = (((min(max(_e121.x, _e121.y), 0f) + _e128) - _e117) / max(_e136, 0.0001f));
                            break;
                        }
                        phi_201_ = ((min(max(_e121.x, _e121.y), 0f) + length(max(_e121, vec2<f32>(0f, 0f)))) - _e117);
                        break;
                    }
                }
                let _e154 = phi_201_;
                phi_207_ = _e154;
            } else {
                let _e156 = (abs(_e93) - _e90);
                phi_207_ = max(_e156.x, _e156.y);
            }
            let _e161 = phi_207_;
            phi_211_ = 1f;
            phi_214_ = clamp((0.5f - _e161), 0f, 1f);
            phi_216_ = _e85;
            loop {
                let _e165 = phi_211_;
                let _e167 = phi_214_;
                let _e169 = phi_216_;
                local = _e167;
                local_1 = _e165;
                if (_e169 != 0u) {
                    let _e174 = g_clip_shapes.member[_e169].bounds;
                    let _e178 = g_clip_shapes.member[_e169].radii;
                    let _e182 = g_clip_shapes.member[_e169].meta_;
                    let _e186 = g_clip_shapes.member[_e169].mask_params;
                    let _e190 = ((_e182.y >> bitcast<u32>(1u)) & 7u);
                    let _e192 = ((_e182.y & 16u) != 0u);
                    if (_e190 == 0u) {
                        let _e195 = (_e174.zw * 0.5f);
                        let _e198 = ((_e71 - _e174.xy) - _e195);
                        switch bitcast<i32>(0u) {
                            default: {
                                if (_e198.x > 0f) {
                                    phi_254_ = _e178.zy;
                                } else {
                                    phi_254_ = _e178.wx;
                                }
                                let _e207 = phi_254_;
                                if (_e198.y > 0f) {
                                    phi_262_ = _e207.x;
                                } else {
                                    phi_262_ = _e207.y;
                                }
                                let _e213 = phi_262_;
                                let _e218 = max(min(_e213, min(_e195.x, _e195.y)), 0f);
                                let _e222 = ((abs(_e198) - _e195) + vec2(_e218));
                                phi_275_ = false;
                                if ((_e182.y & 1u) != 0u) {
                                    phi_275_ = (_e218 > 0f);
                                }
                                let _e225 = phi_275_;
                                if _e225 {
                                    let _e226 = max(_e222, vec2<f32>(0f, 0f));
                                    let _e227 = (_e226 * _e226);
                                    let _e229 = sqrt(length(_e227));
                                    if (_e229 > 0.0001f) {
                                        phi_291_ = (length((_e227 * _e226)) / ((_e229 * _e229) * _e229));
                                    } else {
                                        phi_291_ = 1f;
                                    }
                                    let _e237 = phi_291_;
                                    phi_308_ = (((min(max(_e222.x, _e222.y), 0f) + _e229) - _e218) / max(_e237, 0.0001f));
                                    break;
                                }
                                phi_308_ = ((min(max(_e222.x, _e222.y), 0f) + length(max(_e222, vec2<f32>(0f, 0f)))) - _e218);
                                break;
                            }
                        }
                        let _e255 = phi_308_;
                        let _e257 = clamp((0.5f - _e255), 0f, 1f);
                        phi_314_ = _e257;
                        if _e192 {
                            phi_314_ = (1f - _e257);
                        }
                        let _e260 = phi_314_;
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e267 = ((_e182.z & 32768u) << bitcast<u32>(16u));
                                let _e270 = (((_e182.z & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e271 = (_e182.z & 1023u);
                                if (_e270 == 0u) {
                                    if (_e271 == 0u) {
                                        phi_353_ = bitcast<f32>(_e267);
                                        break;
                                    }
                                    let _e275 = f32(_e271);
                                    if (_e267 != 0u) {
                                        phi_339_ = (_e275 * -0.000000059604645f);
                                    } else {
                                        phi_339_ = (_e275 * 0.000000059604645f);
                                    }
                                    let _e280 = phi_339_;
                                    phi_353_ = _e280;
                                    break;
                                }
                                if (_e270 == 31u) {
                                    phi_353_ = bitcast<f32>(((_e267 | 2139095040u) | (_e271 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_353_ = bitcast<f32>(((_e267 | ((_e270 + 112u) << bitcast<u32>(23u))) | (_e271 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e296 = phi_353_;
                        let _e298 = (_e182.z >> bitcast<u32>(16u));
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e303 = ((_e298 & 32768u) << bitcast<u32>(16u));
                                let _e306 = (((_e298 & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e307 = (_e298 & 1023u);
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
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e338 = ((_e182.w & 32768u) << bitcast<u32>(16u));
                                let _e341 = (((_e182.w & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e342 = (_e182.w & 1023u);
                                if (_e341 == 0u) {
                                    if (_e342 == 0u) {
                                        phi_429_ = bitcast<f32>(_e338);
                                        break;
                                    }
                                    let _e346 = f32(_e342);
                                    if (_e338 != 0u) {
                                        phi_415_ = (_e346 * -0.000000059604645f);
                                    } else {
                                        phi_415_ = (_e346 * 0.000000059604645f);
                                    }
                                    let _e351 = phi_415_;
                                    phi_429_ = _e351;
                                    break;
                                }
                                if (_e341 == 31u) {
                                    phi_429_ = bitcast<f32>(((_e338 | 2139095040u) | (_e342 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_429_ = bitcast<f32>(((_e338 | ((_e341 + 112u) << bitcast<u32>(23u))) | (_e342 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e367 = phi_429_;
                        let _e369 = (_e182.w >> bitcast<u32>(16u));
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e374 = ((_e369 & 32768u) << bitcast<u32>(16u));
                                let _e377 = (((_e369 & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e378 = (_e369 & 1023u);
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
                        phi_477_ = _e165;
                        if (_e296 > 0f) {
                            let _e406 = invarTEXCOORD0_1[1i];
                            phi_477_ = (_e165 * smoothstep(0f, _e296, (_e406 - _e174.y)));
                        }
                        let _e412 = phi_477_;
                        phi_489_ = _e412;
                        if (_e332 > 0f) {
                            let _e418 = invarTEXCOORD0_1[1i];
                            phi_489_ = (_e412 * smoothstep(0f, _e332, ((_e174.y + _e174.w) - _e418)));
                        }
                        let _e423 = phi_489_;
                        phi_499_ = _e423;
                        if (_e367 > 0f) {
                            let _e426 = invarTEXCOORD0_1[0i];
                            phi_499_ = (_e423 * smoothstep(0f, _e367, (_e426 - _e174.x)));
                        }
                        let _e432 = phi_499_;
                        phi_511_ = _e432;
                        if (_e403 > 0f) {
                            let _e438 = invarTEXCOORD0_1[0i];
                            phi_511_ = (_e432 * smoothstep(0f, _e403, ((_e174.x + _e174.z) - _e438)));
                        }
                        let _e443 = phi_511_;
                        phi_212_ = _e443;
                        phi_215_ = min(_e167, _e260);
                    } else {
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e449 = ((_e182.z & 32768u) << bitcast<u32>(16u));
                                let _e452 = (((_e182.z & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e453 = (_e182.z & 1023u);
                                if (_e452 == 0u) {
                                    if (_e453 == 0u) {
                                        phi_549_ = bitcast<f32>(_e449);
                                        break;
                                    }
                                    let _e457 = f32(_e453);
                                    if (_e449 != 0u) {
                                        phi_535_ = (_e457 * -0.000000059604645f);
                                    } else {
                                        phi_535_ = (_e457 * 0.000000059604645f);
                                    }
                                    let _e462 = phi_535_;
                                    phi_549_ = _e462;
                                    break;
                                }
                                if (_e452 == 31u) {
                                    phi_549_ = bitcast<f32>(((_e449 | 2139095040u) | (_e453 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_549_ = bitcast<f32>(((_e449 | ((_e452 + 112u) << bitcast<u32>(23u))) | (_e453 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e478 = phi_549_;
                        let _e480 = (_e182.z >> bitcast<u32>(16u));
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e485 = ((_e480 & 32768u) << bitcast<u32>(16u));
                                let _e488 = (((_e480 & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e489 = (_e480 & 1023u);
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
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e520 = ((_e182.w & 32768u) << bitcast<u32>(16u));
                                let _e523 = (((_e182.w & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e524 = (_e182.w & 1023u);
                                if (_e523 == 0u) {
                                    if (_e524 == 0u) {
                                        phi_625_ = bitcast<f32>(_e520);
                                        break;
                                    }
                                    let _e528 = f32(_e524);
                                    if (_e520 != 0u) {
                                        phi_611_ = (_e528 * -0.000000059604645f);
                                    } else {
                                        phi_611_ = (_e528 * 0.000000059604645f);
                                    }
                                    let _e533 = phi_611_;
                                    phi_625_ = _e533;
                                    break;
                                }
                                if (_e523 == 31u) {
                                    phi_625_ = bitcast<f32>(((_e520 | 2139095040u) | (_e524 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_625_ = bitcast<f32>(((_e520 | ((_e523 + 112u) << bitcast<u32>(23u))) | (_e524 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e549 = phi_625_;
                        let _e551 = (_e182.w >> bitcast<u32>(16u));
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e556 = ((_e551 & 32768u) << bitcast<u32>(16u));
                                let _e559 = (((_e551 & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e560 = (_e551 & 1023u);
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
                        if (_e190 == 1u) {
                            let _e593 = clamp(((dot(_e71, _e186.xy) - _e186.z) * _e186.w), 0f, 1f);
                            switch bitcast<i32>(0u) {
                                default: {
                                    let _e595 = (_e585 - _e549);
                                    if (abs(_e595) > 0.00001f) {
                                        let _e600 = clamp(((_e593 - _e549) / _e595), 0f, 1f);
                                        phi_691_ = ((_e600 * _e600) * (3f - (2f * _e600)));
                                        break;
                                    }
                                    phi_691_ = select(0f, 1f, (_e593 >= _e549));
                                    break;
                                }
                            }
                            let _e608 = phi_691_;
                            phi_732_ = _e608;
                        } else {
                            if (_e190 == 2u) {
                                let _e614 = length(((_e71 - _e186.xy) * _e186.zw));
                                switch bitcast<i32>(0u) {
                                    default: {
                                        let _e616 = (_e585 - _e549);
                                        if (abs(_e616) > 0.00001f) {
                                            let _e621 = clamp(((_e614 - _e549) / _e616), 0f, 1f);
                                            phi_717_ = ((_e621 * _e621) * (3f - (2f * _e621)));
                                            break;
                                        }
                                        phi_717_ = select(0f, 1f, (_e614 >= _e549));
                                        break;
                                    }
                                }
                                let _e629 = phi_717_;
                                phi_731_ = _e629;
                            } else {
                                let _e639 = textureSampleLevel(g_mask_tex, g_mask_smp, mix(_e186.xy, _e186.zw, clamp(((_e71 - _e174.xy) / max(_e174.zw, vec2<f32>(0.0001f, 0.0001f))), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f))), 0f);
                                phi_731_ = (1f - _e639.w);
                            }
                            let _e643 = phi_731_;
                            phi_732_ = _e643;
                        }
                        let _e645 = phi_732_;
                        phi_736_ = _e645;
                        if _e192 {
                            phi_736_ = (1f - _e645);
                        }
                        let _e648 = phi_736_;
                        phi_212_ = (_e165 * clamp(mix(_e478, _e514, _e648), 0f, 1f));
                        phi_215_ = _e167;
                    }
                    let _e653 = phi_212_;
                    let _e655 = phi_215_;
                    local_2 = _e653;
                    local_3 = _e655;
                    local_4 = _e182.x;
                    continue;
                } else {
                    break;
                }
                continuing {
                    let _e812 = local_2;
                    phi_211_ = _e812;
                    let _e815 = local_3;
                    phi_214_ = _e815;
                    let _e818 = local_4;
                    phi_216_ = _e818;
                }
            }
            let _e658 = local;
            let _e660 = local_1;
            let _e661 = (_e658 * _e660);
            phi_757_ = _e661;
            if ((_e78 & 32u) != 0u) {
                let _e665 = invarTEXCOORD0_1[0i];
                let _e667 = invarTEXCOORD3_1[0i];
                let _e670 = invarTEXCOORD3_1[1i];
                phi_757_ = (_e661 * clamp((0.5f + min((_e665 - _e667), (_e670 - _e665))), 0f, 1f));
            }
            let _e677 = phi_757_;
            if (_e677 <= 0f) {
                phi_901_ = vec4<f32>(0f, 0f, 0f, 0f);
                break;
            }
            let _e679 = textureSampleLevel(g_subpixel_atlas, g_subpixel_smp, _e72, 0f);
            if ((_e78 & 268435456u) != 0u) {
                if ((_e78 & 134217728u) != 0u) {
                    phi_776_ = _e679.x;
                } else {
                    phi_776_ = _e679.w;
                }
                let _e687 = phi_776_;
                let _e689 = invarTEXCOORD3_1[3i];
                phi_801_ = _e74;
                phi_802_ = _e689;
                if ((_e78 & 33u) == 1u) {
                    let _e693 = invarTEXCOORD0_1[0i];
                    let _e695 = invarTEXCOORD7_1[0i];
                    let _e698 = invarTEXCOORD7_1[1i];
                    let _e700 = invarTEXCOORD7_1[2i];
                    let _e705 = mix(_e74, _e75, vec4(smoothstep(_e698, max(_e700, (_e698 + 0.5f)), (_e693 - _e695))));
                    phi_801_ = _e705;
                    phi_802_ = pow(clamp(dot(_e705.xyz, vec3<f32>(0.2126f, 0.7152f, 0.0722f)), 0f, 1f), 0.45454544f);
                }
                let _e711 = phi_801_;
                let _e713 = phi_802_;
                phi_808_ = false;
                if ((_e78 & 16u) != 0u) {
                    phi_808_ = (_e687 > 0f);
                }
                let _e718 = phi_808_;
                phi_822_ = _e687;
                if _e718 {
                    let _e719 = (2f * _e713);
                    let _e727 = mix(_e687, pow(_e687, 0.74f), (clamp((1f - _e719), 0f, 1f) * 0.85f));
                    phi_822_ = mix(_e727, (_e727 * _e727), (clamp((_e719 - 1f), 0f, 1f) * 0.16f));
                }
                let _e731 = phi_822_;
                let _e735 = clamp(((_e731 * _e711.w) * _e677), 0f, 1f);
                if ((_e78 & 2147483648u) != 0u) {
                    let _e739 = clamp(_e711.xyz, vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                    if (_e739.x <= 0.0031308f) {
                        phi_844_ = (_e739.x * 12.92f);
                    } else {
                        phi_844_ = ((1.055f * pow(max(_e739.x, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e748 = phi_844_;
                    if (_e739.y <= 0.0031308f) {
                        phi_855_ = (_e739.y * 12.92f);
                    } else {
                        phi_855_ = ((1.055f * pow(max(_e739.y, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e757 = phi_855_;
                    if (_e739.z <= 0.0031308f) {
                        phi_866_ = (_e739.z * 12.92f);
                    } else {
                        phi_866_ = ((1.055f * pow(max(_e739.z, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e766 = phi_866_;
                    phi_869_ = vec3<f32>(_e748, _e757, _e766);
                } else {
                    phi_869_ = _e711.xyz;
                }
                let _e770 = phi_869_;
                let _e771 = (_e770 * _e735);
                phi_901_ = vec4<f32>(_e771.x, _e771.y, _e771.z, _e735);
                break;
            }
            phi_895_ = _e679;
            if ((_e78 & 16u) != 0u) {
                let _e779 = invarTEXCOORD3_1[3i];
                let _e780 = (2f * _e779);
                let _e790 = mix(_e679, (_e679 * (vec4<f32>(2f, 2f, 2f, 2f) - _e679)), vec4((clamp((1f - _e780), 0f, 1f) * 0.36f)));
                phi_895_ = mix(_e790, (_e790 * _e790), vec4((clamp((_e780 - 1f), 0f, 1f) * 0.16f)));
            }
            let _e795 = phi_895_;
            let _e797 = invarTEXCOORD3_1[2i];
            phi_901_ = clamp((_e795 * (_e797 * _e677)), vec4<f32>(0f, 0f, 0f, 0f), vec4<f32>(1f, 1f, 1f, 1f));
            break;
        }
    }
    let _e802 = phi_901_;
    outvarSV_Target0_ = _e802;
    return;
}

@fragment
fn ps_main(@location(0) invarTEXCOORD0_: vec2<f32>, @location(1) invarTEXCOORD1_: vec2<f32>, @location(2) @interpolate(flat) invarTEXCOORD2_: vec4<f32>, @location(3) @interpolate(flat) invarTEXCOORD3_: vec4<f32>, @location(4) @interpolate(flat) invarTEXCOORD4_: vec4<u32>, @location(5) @interpolate(flat) invarTEXCOORD5_: vec4<f32>, @location(6) @interpolate(flat) invarTEXCOORD6_: vec4<f32>, @location(7) @interpolate(flat) invarTEXCOORD7_: vec4<f32>) -> @location(0) vec4<f32> {
    invarTEXCOORD0_1 = invarTEXCOORD0_;
    invarTEXCOORD1_1 = invarTEXCOORD1_;
    invarTEXCOORD2_1 = invarTEXCOORD2_;
    invarTEXCOORD3_1 = invarTEXCOORD3_;
    invarTEXCOORD4_1 = invarTEXCOORD4_;
    invarTEXCOORD5_1 = invarTEXCOORD5_;
    invarTEXCOORD6_1 = invarTEXCOORD6_;
    invarTEXCOORD7_1 = invarTEXCOORD7_;
    ps_main_1();
    let _e17 = outvarSV_Target0_;
    return _e17;
}
