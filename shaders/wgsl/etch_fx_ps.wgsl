// HLSL source SHA-256 a0efc9662e1d44dea5a93cc32d723e879b3b3a92ff87b72fa015d35b6c57bf54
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
var g_mask_tex: texture_2d<f32>;
@group(2) @binding(1)
var g_mask_smp: sampler;
@group(2) @binding(2)
var<storage> g_clip_shapes: typeStructuredBufferClipShapeGpu;
var<private> invarTEXCOORD0_1: vec2<f32>;
var<private> invarTEXCOORD1_1: vec4<f32>;
var<private> invarTEXCOORD2_1: vec4<f32>;
var<private> invarTEXCOORD3_1: vec4<f32>;
var<private> invarTEXCOORD4_1: vec4<f32>;
var<private> invarTEXCOORD5_1: vec4<f32>;
var<private> invarTEXCOORD6_1: vec4<f32>;
var<private> invarTEXCOORD7_1: vec4<f32>;
var<private> invarTEXCOORD8_1: vec4<f32>;
var<private> invarTEXCOORD9_1: vec4<u32>;
var<private> outvarSV_Target0_: vec4<f32>;

fn ps_main_1() {
    var phi_204_: bool;
    var phi_220_: vec2<f32>;
    var phi_228_: f32;
    var phi_241_: bool;
    var phi_257_: f32;
    var phi_274_: f32;
    var phi_280_: f32;
    var phi_284_: f32;
    var phi_287_: f32;
    var phi_289_: u32;
    var phi_327_: vec2<f32>;
    var phi_335_: f32;
    var phi_348_: bool;
    var phi_364_: f32;
    var phi_381_: f32;
    var phi_387_: f32;
    var phi_412_: f32;
    var phi_426_: f32;
    var phi_450_: f32;
    var phi_464_: f32;
    var phi_488_: f32;
    var phi_502_: f32;
    var phi_526_: f32;
    var phi_540_: f32;
    var phi_550_: f32;
    var phi_562_: f32;
    var phi_572_: f32;
    var phi_584_: f32;
    var phi_608_: f32;
    var phi_622_: f32;
    var phi_646_: f32;
    var phi_660_: f32;
    var phi_684_: f32;
    var phi_698_: f32;
    var phi_722_: f32;
    var phi_736_: f32;
    var phi_764_: f32;
    var phi_790_: f32;
    var phi_804_: f32;
    var phi_805_: f32;
    var phi_809_: f32;
    var phi_285_: f32;
    var phi_288_: f32;
    var local: f32;
    var local_1: f32;
    var phi_838_: vec2<f32>;
    var phi_846_: f32;
    var phi_859_: bool;
    var phi_875_: f32;
    var phi_892_: f32;
    var local_2: f32;
    var local_3: f32;
    var local_4: f32;
    var local_5: f32;
    var phi_923_: f32;
    var phi_946_: f32;
    var local_6: f32;
    var local_7: f32;
    var phi_991_: vec4<f32>;
    var phi_1012_: vec2<f32>;
    var phi_1065_: vec4<f32>;
    var phi_1066_: vec4<f32>;
    var phi_1067_: vec4<f32>;
    var phi_1068_: vec4<f32>;
    var phi_1102_: vec4<f32>;
    var phi_1122_: f32;
    var phi_1133_: f32;
    var phi_1144_: f32;
    var phi_1163_: f32;
    var phi_1174_: f32;
    var phi_1185_: f32;
    var phi_1187_: vec4<f32>;
    var phi_1199_: vec2<f32>;
    var phi_1207_: f32;
    var phi_1220_: bool;
    var phi_1236_: f32;
    var phi_1253_: f32;
    var phi_1475_: f32;
    var phi_1476_: f32;
    var phi_1480_: vec2<f32>;
    var phi_1506_: bool;
    var phi_1525_: vec4<f32>;
    var phi_1548_: bool;
    var phi_1606_: f32;
    var phi_1624_: f32;
    var phi_1625_: f32;
    var phi_1626_: f32;
    var phi_1627_: f32;
    var phi_1647_: f32;
    var phi_1653_: f32;
    var phi_1658_: f32;
    var phi_1669_: f32;
    var phi_1673_: f32;
    var phi_1674_: f32;
    var phi_1692_: bool;
    var phi_1711_: vec4<f32>;
    var phi_1716_: vec4<f32>;
    var phi_1717_: vec4<f32>;
    var phi_1718_: vec4<f32>;
    var phi_1719_: vec4<f32>;
    var phi_1720_: vec4<f32>;
    var phi_1728_: bool;
    var phi_1746_: f32;
    var phi_1757_: f32;
    var phi_1768_: f32;
    var phi_1772_: vec4<f32>;
    var phi_1773_: vec4<f32>;
    var local_8: f32;
    var local_9: f32;
    var local_10: u32;

    let _e138 = invarTEXCOORD0_1;
    let _e139 = invarTEXCOORD1_1;
    let _e140 = invarTEXCOORD2_1;
    let _e141 = invarTEXCOORD3_1;
    let _e142 = invarTEXCOORD4_1;
    let _e143 = invarTEXCOORD5_1;
    let _e144 = invarTEXCOORD6_1;
    let _e145 = invarTEXCOORD7_1;
    switch bitcast<i32>(0u) {
        default: {
            let _e148 = invarTEXCOORD9_1[0i];
            let _e150 = invarTEXCOORD9_1[1i];
            let _e152 = invarTEXCOORD9_1[3i];
            let _e153 = bitcast<f32>(_e152);
            let _e157 = invarTEXCOORD9_1[2i];
            let _e158 = _e140.zw;
            let _e159 = _e140.xy;
            let _e162 = (max((_e158 - _e159), vec2<f32>(0f, 0f)) * 0.5f);
            let _e165 = (_e138 - ((_e159 + _e158) * 0.5f));
            phi_204_ = false;
            if ((_e150 & 4u) != 0u) {
                phi_204_ = (_e153 != 0f);
            }
            let _e168 = phi_204_;
            if _e168 {
                let _e170 = vec4(abs(_e153));
                switch bitcast<i32>(0u) {
                    default: {
                        if (_e165.x > 0f) {
                            phi_220_ = _e170.zy;
                        } else {
                            phi_220_ = _e170.wx;
                        }
                        let _e178 = phi_220_;
                        if (_e165.y > 0f) {
                            phi_228_ = _e178.x;
                        } else {
                            phi_228_ = _e178.y;
                        }
                        let _e184 = phi_228_;
                        let _e189 = max(min(_e184, min(_e162.x, _e162.y)), 0f);
                        let _e193 = ((abs(_e165) - _e162) + vec2(_e189));
                        phi_241_ = false;
                        if (_e153 < 0f) {
                            phi_241_ = (_e189 > 0f);
                        }
                        let _e196 = phi_241_;
                        if _e196 {
                            let _e197 = max(_e193, vec2<f32>(0f, 0f));
                            let _e198 = (_e197 * _e197);
                            let _e200 = sqrt(length(_e198));
                            if (_e200 > 0.0001f) {
                                phi_257_ = (length((_e198 * _e197)) / ((_e200 * _e200) * _e200));
                            } else {
                                phi_257_ = 1f;
                            }
                            let _e208 = phi_257_;
                            phi_274_ = (((min(max(_e193.x, _e193.y), 0f) + _e200) - _e189) / max(_e208, 0.0001f));
                            break;
                        }
                        phi_274_ = ((min(max(_e193.x, _e193.y), 0f) + length(max(_e193, vec2<f32>(0f, 0f)))) - _e189);
                        break;
                    }
                }
                let _e226 = phi_274_;
                phi_280_ = _e226;
            } else {
                let _e228 = (abs(_e165) - _e162);
                phi_280_ = max(_e228.x, _e228.y);
            }
            let _e233 = phi_280_;
            phi_284_ = 1f;
            phi_287_ = clamp((0.5f - _e233), 0f, 1f);
            phi_289_ = _e157;
            loop {
                let _e237 = phi_284_;
                let _e239 = phi_287_;
                let _e241 = phi_289_;
                local = _e239;
                local_1 = _e237;
                if (_e241 != 0u) {
                    let _e246 = g_clip_shapes.member[_e241].bounds;
                    let _e250 = g_clip_shapes.member[_e241].radii;
                    let _e254 = g_clip_shapes.member[_e241].meta_;
                    let _e258 = g_clip_shapes.member[_e241].mask_params;
                    let _e262 = ((_e254.y >> bitcast<u32>(1u)) & 7u);
                    let _e264 = ((_e254.y & 16u) != 0u);
                    if (_e262 == 0u) {
                        let _e267 = (_e246.zw * 0.5f);
                        let _e270 = ((_e138 - _e246.xy) - _e267);
                        switch bitcast<i32>(0u) {
                            default: {
                                if (_e270.x > 0f) {
                                    phi_327_ = _e250.zy;
                                } else {
                                    phi_327_ = _e250.wx;
                                }
                                let _e279 = phi_327_;
                                if (_e270.y > 0f) {
                                    phi_335_ = _e279.x;
                                } else {
                                    phi_335_ = _e279.y;
                                }
                                let _e285 = phi_335_;
                                let _e290 = max(min(_e285, min(_e267.x, _e267.y)), 0f);
                                let _e294 = ((abs(_e270) - _e267) + vec2(_e290));
                                phi_348_ = false;
                                if ((_e254.y & 1u) != 0u) {
                                    phi_348_ = (_e290 > 0f);
                                }
                                let _e297 = phi_348_;
                                if _e297 {
                                    let _e298 = max(_e294, vec2<f32>(0f, 0f));
                                    let _e299 = (_e298 * _e298);
                                    let _e301 = sqrt(length(_e299));
                                    if (_e301 > 0.0001f) {
                                        phi_364_ = (length((_e299 * _e298)) / ((_e301 * _e301) * _e301));
                                    } else {
                                        phi_364_ = 1f;
                                    }
                                    let _e309 = phi_364_;
                                    phi_381_ = (((min(max(_e294.x, _e294.y), 0f) + _e301) - _e290) / max(_e309, 0.0001f));
                                    break;
                                }
                                phi_381_ = ((min(max(_e294.x, _e294.y), 0f) + length(max(_e294, vec2<f32>(0f, 0f)))) - _e290);
                                break;
                            }
                        }
                        let _e327 = phi_381_;
                        let _e329 = clamp((0.5f - _e327), 0f, 1f);
                        phi_387_ = _e329;
                        if _e264 {
                            phi_387_ = (1f - _e329);
                        }
                        let _e332 = phi_387_;
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e339 = ((_e254.z & 32768u) << bitcast<u32>(16u));
                                let _e342 = (((_e254.z & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e343 = (_e254.z & 1023u);
                                if (_e342 == 0u) {
                                    if (_e343 == 0u) {
                                        phi_426_ = bitcast<f32>(_e339);
                                        break;
                                    }
                                    let _e347 = f32(_e343);
                                    if (_e339 != 0u) {
                                        phi_412_ = (_e347 * -0.000000059604645f);
                                    } else {
                                        phi_412_ = (_e347 * 0.000000059604645f);
                                    }
                                    let _e352 = phi_412_;
                                    phi_426_ = _e352;
                                    break;
                                }
                                if (_e342 == 31u) {
                                    phi_426_ = bitcast<f32>(((_e339 | 2139095040u) | (_e343 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_426_ = bitcast<f32>(((_e339 | ((_e342 + 112u) << bitcast<u32>(23u))) | (_e343 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e368 = phi_426_;
                        let _e370 = (_e254.z >> bitcast<u32>(16u));
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e375 = ((_e370 & 32768u) << bitcast<u32>(16u));
                                let _e378 = (((_e370 & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e379 = (_e370 & 1023u);
                                if (_e378 == 0u) {
                                    if (_e379 == 0u) {
                                        phi_464_ = bitcast<f32>(_e375);
                                        break;
                                    }
                                    let _e383 = f32(_e379);
                                    if (_e375 != 0u) {
                                        phi_450_ = (_e383 * -0.000000059604645f);
                                    } else {
                                        phi_450_ = (_e383 * 0.000000059604645f);
                                    }
                                    let _e388 = phi_450_;
                                    phi_464_ = _e388;
                                    break;
                                }
                                if (_e378 == 31u) {
                                    phi_464_ = bitcast<f32>(((_e375 | 2139095040u) | (_e379 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_464_ = bitcast<f32>(((_e375 | ((_e378 + 112u) << bitcast<u32>(23u))) | (_e379 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e404 = phi_464_;
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e410 = ((_e254.w & 32768u) << bitcast<u32>(16u));
                                let _e413 = (((_e254.w & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e414 = (_e254.w & 1023u);
                                if (_e413 == 0u) {
                                    if (_e414 == 0u) {
                                        phi_502_ = bitcast<f32>(_e410);
                                        break;
                                    }
                                    let _e418 = f32(_e414);
                                    if (_e410 != 0u) {
                                        phi_488_ = (_e418 * -0.000000059604645f);
                                    } else {
                                        phi_488_ = (_e418 * 0.000000059604645f);
                                    }
                                    let _e423 = phi_488_;
                                    phi_502_ = _e423;
                                    break;
                                }
                                if (_e413 == 31u) {
                                    phi_502_ = bitcast<f32>(((_e410 | 2139095040u) | (_e414 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_502_ = bitcast<f32>(((_e410 | ((_e413 + 112u) << bitcast<u32>(23u))) | (_e414 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e439 = phi_502_;
                        let _e441 = (_e254.w >> bitcast<u32>(16u));
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e446 = ((_e441 & 32768u) << bitcast<u32>(16u));
                                let _e449 = (((_e441 & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e450 = (_e441 & 1023u);
                                if (_e449 == 0u) {
                                    if (_e450 == 0u) {
                                        phi_540_ = bitcast<f32>(_e446);
                                        break;
                                    }
                                    let _e454 = f32(_e450);
                                    if (_e446 != 0u) {
                                        phi_526_ = (_e454 * -0.000000059604645f);
                                    } else {
                                        phi_526_ = (_e454 * 0.000000059604645f);
                                    }
                                    let _e459 = phi_526_;
                                    phi_540_ = _e459;
                                    break;
                                }
                                if (_e449 == 31u) {
                                    phi_540_ = bitcast<f32>(((_e446 | 2139095040u) | (_e450 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_540_ = bitcast<f32>(((_e446 | ((_e449 + 112u) << bitcast<u32>(23u))) | (_e450 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e475 = phi_540_;
                        phi_550_ = _e237;
                        if (_e368 > 0f) {
                            let _e478 = invarTEXCOORD0_1[1i];
                            phi_550_ = (_e237 * smoothstep(0f, _e368, (_e478 - _e246.y)));
                        }
                        let _e484 = phi_550_;
                        phi_562_ = _e484;
                        if (_e404 > 0f) {
                            let _e490 = invarTEXCOORD0_1[1i];
                            phi_562_ = (_e484 * smoothstep(0f, _e404, ((_e246.y + _e246.w) - _e490)));
                        }
                        let _e495 = phi_562_;
                        phi_572_ = _e495;
                        if (_e439 > 0f) {
                            let _e498 = invarTEXCOORD0_1[0i];
                            phi_572_ = (_e495 * smoothstep(0f, _e439, (_e498 - _e246.x)));
                        }
                        let _e504 = phi_572_;
                        phi_584_ = _e504;
                        if (_e475 > 0f) {
                            let _e510 = invarTEXCOORD0_1[0i];
                            phi_584_ = (_e504 * smoothstep(0f, _e475, ((_e246.x + _e246.z) - _e510)));
                        }
                        let _e515 = phi_584_;
                        phi_285_ = _e515;
                        phi_288_ = min(_e239, _e332);
                    } else {
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e521 = ((_e254.z & 32768u) << bitcast<u32>(16u));
                                let _e524 = (((_e254.z & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e525 = (_e254.z & 1023u);
                                if (_e524 == 0u) {
                                    if (_e525 == 0u) {
                                        phi_622_ = bitcast<f32>(_e521);
                                        break;
                                    }
                                    let _e529 = f32(_e525);
                                    if (_e521 != 0u) {
                                        phi_608_ = (_e529 * -0.000000059604645f);
                                    } else {
                                        phi_608_ = (_e529 * 0.000000059604645f);
                                    }
                                    let _e534 = phi_608_;
                                    phi_622_ = _e534;
                                    break;
                                }
                                if (_e524 == 31u) {
                                    phi_622_ = bitcast<f32>(((_e521 | 2139095040u) | (_e525 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_622_ = bitcast<f32>(((_e521 | ((_e524 + 112u) << bitcast<u32>(23u))) | (_e525 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e550 = phi_622_;
                        let _e552 = (_e254.z >> bitcast<u32>(16u));
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e557 = ((_e552 & 32768u) << bitcast<u32>(16u));
                                let _e560 = (((_e552 & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e561 = (_e552 & 1023u);
                                if (_e560 == 0u) {
                                    if (_e561 == 0u) {
                                        phi_660_ = bitcast<f32>(_e557);
                                        break;
                                    }
                                    let _e565 = f32(_e561);
                                    if (_e557 != 0u) {
                                        phi_646_ = (_e565 * -0.000000059604645f);
                                    } else {
                                        phi_646_ = (_e565 * 0.000000059604645f);
                                    }
                                    let _e570 = phi_646_;
                                    phi_660_ = _e570;
                                    break;
                                }
                                if (_e560 == 31u) {
                                    phi_660_ = bitcast<f32>(((_e557 | 2139095040u) | (_e561 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_660_ = bitcast<f32>(((_e557 | ((_e560 + 112u) << bitcast<u32>(23u))) | (_e561 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e586 = phi_660_;
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e592 = ((_e254.w & 32768u) << bitcast<u32>(16u));
                                let _e595 = (((_e254.w & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e596 = (_e254.w & 1023u);
                                if (_e595 == 0u) {
                                    if (_e596 == 0u) {
                                        phi_698_ = bitcast<f32>(_e592);
                                        break;
                                    }
                                    let _e600 = f32(_e596);
                                    if (_e592 != 0u) {
                                        phi_684_ = (_e600 * -0.000000059604645f);
                                    } else {
                                        phi_684_ = (_e600 * 0.000000059604645f);
                                    }
                                    let _e605 = phi_684_;
                                    phi_698_ = _e605;
                                    break;
                                }
                                if (_e595 == 31u) {
                                    phi_698_ = bitcast<f32>(((_e592 | 2139095040u) | (_e596 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_698_ = bitcast<f32>(((_e592 | ((_e595 + 112u) << bitcast<u32>(23u))) | (_e596 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e621 = phi_698_;
                        let _e623 = (_e254.w >> bitcast<u32>(16u));
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e628 = ((_e623 & 32768u) << bitcast<u32>(16u));
                                let _e631 = (((_e623 & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e632 = (_e623 & 1023u);
                                if (_e631 == 0u) {
                                    if (_e632 == 0u) {
                                        phi_736_ = bitcast<f32>(_e628);
                                        break;
                                    }
                                    let _e636 = f32(_e632);
                                    if (_e628 != 0u) {
                                        phi_722_ = (_e636 * -0.000000059604645f);
                                    } else {
                                        phi_722_ = (_e636 * 0.000000059604645f);
                                    }
                                    let _e641 = phi_722_;
                                    phi_736_ = _e641;
                                    break;
                                }
                                if (_e631 == 31u) {
                                    phi_736_ = bitcast<f32>(((_e628 | 2139095040u) | (_e632 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_736_ = bitcast<f32>(((_e628 | ((_e631 + 112u) << bitcast<u32>(23u))) | (_e632 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e657 = phi_736_;
                        if (_e262 == 1u) {
                            let _e665 = clamp(((dot(_e138, _e258.xy) - _e258.z) * _e258.w), 0f, 1f);
                            switch bitcast<i32>(0u) {
                                default: {
                                    let _e667 = (_e657 - _e621);
                                    if (abs(_e667) > 0.00001f) {
                                        let _e672 = clamp(((_e665 - _e621) / _e667), 0f, 1f);
                                        phi_764_ = ((_e672 * _e672) * (3f - (2f * _e672)));
                                        break;
                                    }
                                    phi_764_ = select(0f, 1f, (_e665 >= _e621));
                                    break;
                                }
                            }
                            let _e680 = phi_764_;
                            phi_805_ = _e680;
                        } else {
                            if (_e262 == 2u) {
                                let _e686 = length(((_e138 - _e258.xy) * _e258.zw));
                                switch bitcast<i32>(0u) {
                                    default: {
                                        let _e688 = (_e657 - _e621);
                                        if (abs(_e688) > 0.00001f) {
                                            let _e693 = clamp(((_e686 - _e621) / _e688), 0f, 1f);
                                            phi_790_ = ((_e693 * _e693) * (3f - (2f * _e693)));
                                            break;
                                        }
                                        phi_790_ = select(0f, 1f, (_e686 >= _e621));
                                        break;
                                    }
                                }
                                let _e701 = phi_790_;
                                phi_804_ = _e701;
                            } else {
                                let _e711 = textureSampleLevel(g_mask_tex, g_mask_smp, mix(_e258.xy, _e258.zw, clamp(((_e138 - _e246.xy) / max(_e246.zw, vec2<f32>(0.0001f, 0.0001f))), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f))), 0f);
                                phi_804_ = (1f - _e711.w);
                            }
                            let _e715 = phi_804_;
                            phi_805_ = _e715;
                        }
                        let _e717 = phi_805_;
                        phi_809_ = _e717;
                        if _e264 {
                            phi_809_ = (1f - _e717);
                        }
                        let _e720 = phi_809_;
                        phi_285_ = (_e237 * clamp(mix(_e550, _e586, _e720), 0f, 1f));
                        phi_288_ = _e239;
                    }
                    let _e725 = phi_285_;
                    let _e727 = phi_288_;
                    local_8 = _e725;
                    local_9 = _e727;
                    local_10 = _e254.x;
                    continue;
                } else {
                    break;
                }
                continuing {
                    let _e1659 = local_8;
                    phi_284_ = _e1659;
                    let _e1662 = local_9;
                    phi_287_ = _e1662;
                    let _e1665 = local_10;
                    phi_289_ = _e1665;
                }
            }
            let _e730 = local;
            let _e732 = local_1;
            let _e733 = (_e730 * _e732);
            if (_e733 <= 0f) {
                phi_1773_ = vec4<f32>(0f, 0f, 0f, 0f);
                break;
            }
            let _e736 = max(_e139.zw, vec2<f32>(0.0001f, 0.0001f));
            let _e737 = (_e736 * 0.5f);
            let _e738 = _e139.xy;
            let _e740 = (_e138 - (_e738 + _e737));
            if (_e148 == 12u) {
                switch bitcast<i32>(0u) {
                    default: {
                        local_4 = _e740.x;
                        if (_e740.x > 0f) {
                            phi_838_ = _e141.zy;
                        } else {
                            phi_838_ = _e141.wx;
                        }
                        let _e750 = phi_838_;
                        local_2 = _e740.y;
                        local_6 = _e740.y;
                        if (_e740.y > 0f) {
                            phi_846_ = _e750.x;
                        } else {
                            phi_846_ = _e750.y;
                        }
                        let _e756 = phi_846_;
                        let _e761 = max(min(_e756, min(_e737.x, _e737.y)), 0f);
                        let _e765 = ((abs(_e740) - _e737) + vec2(_e761));
                        phi_859_ = false;
                        local_3 = _e737.y;
                        local_5 = _e737.x;
                        local_7 = _e737.y;
                        if ((_e150 & 32u) != 0u) {
                            phi_859_ = (_e761 > 0f);
                        }
                        let _e768 = phi_859_;
                        if _e768 {
                            let _e769 = max(_e765, vec2<f32>(0f, 0f));
                            let _e770 = (_e769 * _e769);
                            let _e772 = sqrt(length(_e770));
                            if (_e772 > 0.0001f) {
                                phi_875_ = (length((_e770 * _e769)) / ((_e772 * _e772) * _e772));
                            } else {
                                phi_875_ = 1f;
                            }
                            let _e780 = phi_875_;
                            phi_892_ = (((min(max(_e765.x, _e765.y), 0f) + _e772) - _e761) / max(_e780, 0.0001f));
                            break;
                        }
                        phi_892_ = ((min(max(_e765.x, _e765.y), 0f) + length(max(_e765, vec2<f32>(0f, 0f)))) - _e761);
                        break;
                    }
                }
                let _e798 = phi_892_;
                let _e800 = invarTEXCOORD7_1[2i];
                let _e802 = invarTEXCOORD8_1[1i];
                let _e803 = max(_e802, 0.5f);
                let _e812 = max((clamp((0.5f - (_e798 / _e803)), 0f, 1f) - clamp((0.5f - ((_e798 + _e800) / _e803)), 0f, 1f)), 0f);
                let _e814 = local_2;
                let _e816 = local_3;
                let _e819 = local_4;
                let _e821 = local_5;
                let _e825 = invarTEXCOORD7_1[0i];
                let _e826 = (atan2((_e814 / _e816), (_e819 / _e821)) - _e825);
                let _e829 = fract((_e826 * -0.15915494f));
                phi_923_ = _e829;
                if ((_e150 & 1u) != 0u) {
                    phi_923_ = min(_e829, fract((0.5f - (_e826 * 0.15915494f))));
                }
                let _e836 = phi_923_;
                let _e838 = invarTEXCOORD7_1[1i];
                let _e842 = clamp((1f - (_e836 / max(_e838, 0.001f))), 0f, 1f);
                let _e846 = ((_e842 * _e842) * (3f - (2f * _e842)));
                let _e848 = invarTEXCOORD7_1[3i];
                if (_e848 > 0f) {
                    phi_946_ = clamp((1f - (abs((_e798 + (0.5f * _e800))) / _e848)), 0f, 1f);
                } else {
                    phi_946_ = 0f;
                }
                let _e857 = phi_946_;
                let _e868 = invarTEXCOORD6_1[3i];
                let _e878 = invarTEXCOORD4_1[3i];
                let _e883 = ((vec4<f32>(_e144.x, _e144.y, _e144.z, 1f) * ((_e868 * _e812) * (1f - _e846))) + (vec4<f32>(_e142.x, _e142.y, _e142.z, 1f) * ((_e878 * _e846) * (_e812 + ((((_e857 * _e857) * _e857) * 0.5f) * (1f - _e812))))));
                phi_991_ = _e883;
                if ((_e150 & 2u) != 0u) {
                    let _e892 = invarTEXCOORD8_1[0i];
                    let _e895 = local_6;
                    let _e898 = local_7;
                    phi_991_ = max(_e883, vec4((((clamp((0.5f - _e798), 0f, 1f) - clamp((-0.5f - _e798), 0f, 1f)) * _e892) * clamp((-(_e895) / _e898), 0f, 1f))));
                }
                let _e905 = phi_991_;
                phi_1720_ = _e905;
            } else {
                if (_e148 == 11u) {
                    let _e909 = clamp(((_e740 + _e737) / _e736), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f));
                    let _e911 = invarTEXCOORD8_1[1i];
                    phi_1012_ = _e909;
                    if (_e911 != 0f) {
                        phi_1012_ = clamp((_e909 + (sin(((_e909.yx * 3.1415927f) + vec2(_e911))) * 0.12f)), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f));
                    }
                    let _e922 = phi_1012_;
                    let _e924 = ((_e150 & 1u) != 0u);
                    phi_1065_ = _e143;
                    phi_1066_ = _e145;
                    phi_1067_ = _e144;
                    phi_1068_ = _e142;
                    if _e924 {
                        let _e925 = _e142.xyz;
                        let _e931 = pow(max(vec3<f32>(dot(_e925, vec3<f32>(0.41222146f, 0.53633255f, 0.051445995f)), dot(_e925, vec3<f32>(0.2119035f, 0.6806995f, 0.10739696f)), dot(_e925, vec3<f32>(0.08830246f, 0.28171885f, 0.6299787f))), vec3<f32>(0f, 0f, 0f)), vec3<f32>(0.33333334f, 0.33333334f, 0.33333334f));
                        let _e935 = vec3<f32>(dot(_e931, vec3<f32>(0.21045426f, 0.7936178f, -0.004072047f)), dot(_e931, vec3<f32>(1.9779985f, -2.4285922f, 0.4505937f)), dot(_e931, vec3<f32>(0.025904037f, 0.78277177f, -0.80867577f)));
                        let _e941 = _e144.xyz;
                        let _e947 = pow(max(vec3<f32>(dot(_e941, vec3<f32>(0.41222146f, 0.53633255f, 0.051445995f)), dot(_e941, vec3<f32>(0.2119035f, 0.6806995f, 0.10739696f)), dot(_e941, vec3<f32>(0.08830246f, 0.28171885f, 0.6299787f))), vec3<f32>(0f, 0f, 0f)), vec3<f32>(0.33333334f, 0.33333334f, 0.33333334f));
                        let _e951 = vec3<f32>(dot(_e947, vec3<f32>(0.21045426f, 0.7936178f, -0.004072047f)), dot(_e947, vec3<f32>(1.9779985f, -2.4285922f, 0.4505937f)), dot(_e947, vec3<f32>(0.025904037f, 0.78277177f, -0.80867577f)));
                        let _e957 = _e143.xyz;
                        let _e963 = pow(max(vec3<f32>(dot(_e957, vec3<f32>(0.41222146f, 0.53633255f, 0.051445995f)), dot(_e957, vec3<f32>(0.2119035f, 0.6806995f, 0.10739696f)), dot(_e957, vec3<f32>(0.08830246f, 0.28171885f, 0.6299787f))), vec3<f32>(0f, 0f, 0f)), vec3<f32>(0.33333334f, 0.33333334f, 0.33333334f));
                        let _e967 = vec3<f32>(dot(_e963, vec3<f32>(0.21045426f, 0.7936178f, -0.004072047f)), dot(_e963, vec3<f32>(1.9779985f, -2.4285922f, 0.4505937f)), dot(_e963, vec3<f32>(0.025904037f, 0.78277177f, -0.80867577f)));
                        let _e973 = _e145.xyz;
                        let _e979 = pow(max(vec3<f32>(dot(_e973, vec3<f32>(0.41222146f, 0.53633255f, 0.051445995f)), dot(_e973, vec3<f32>(0.2119035f, 0.6806995f, 0.10739696f)), dot(_e973, vec3<f32>(0.08830246f, 0.28171885f, 0.6299787f))), vec3<f32>(0f, 0f, 0f)), vec3<f32>(0.33333334f, 0.33333334f, 0.33333334f));
                        let _e983 = vec3<f32>(dot(_e979, vec3<f32>(0.21045426f, 0.7936178f, -0.004072047f)), dot(_e979, vec3<f32>(1.9779985f, -2.4285922f, 0.4505937f)), dot(_e979, vec3<f32>(0.025904037f, 0.78277177f, -0.80867577f)));
                        phi_1065_ = vec4<f32>(_e967.x, _e967.y, _e967.z, _e143.w);
                        phi_1066_ = vec4<f32>(_e983.x, _e983.y, _e983.z, _e145.w);
                        phi_1067_ = vec4<f32>(_e951.x, _e951.y, _e951.z, _e144.w);
                        phi_1068_ = vec4<f32>(_e935.x, _e935.y, _e935.z, _e142.w);
                    }
                    let _e990 = phi_1065_;
                    let _e992 = phi_1066_;
                    let _e994 = phi_1067_;
                    let _e996 = phi_1068_;
                    let _e998 = vec4(_e922.x);
                    let _e1003 = mix(mix(_e996, _e994, _e998), mix(_e992, _e990, _e998), vec4(_e922.y));
                    phi_1102_ = _e1003;
                    if _e924 {
                        let _e1019 = vec3<f32>(((_e1003.x + (0.39633778f * _e1003.y)) + (0.21580376f * _e1003.z)), ((_e1003.x - (0.105561346f * _e1003.y)) - (0.06385417f * _e1003.z)), ((_e1003.x - (0.08948418f * _e1003.y)) - (1.2914855f * _e1003.z)));
                        let _e1021 = ((_e1019 * _e1019) * _e1019);
                        let _e1026 = clamp(vec3<f32>(dot(_e1021, vec3<f32>(4.0767417f, -3.3077116f, 0.23096994f)), dot(_e1021, vec3<f32>(-1.268438f, 2.6097574f, -0.34131938f)), dot(_e1021, vec3<f32>(-0.0041960864f, -0.7034186f, 1.7076147f))), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                        phi_1102_ = vec4<f32>(_e1026.x, _e1026.y, _e1026.z, _e1003.w);
                    }
                    let _e1033 = phi_1102_;
                    let _e1035 = invarTEXCOORD8_1[0i];
                    phi_1187_ = _e1033;
                    if (_e1035 > 0f) {
                        if (_e1033.x <= 0.0031308f) {
                            phi_1122_ = (_e1033.x * 12.92f);
                        } else {
                            phi_1122_ = ((1.055f * pow(max(_e1033.x, 0f), 0.41666666f)) - 0.055f);
                        }
                        let _e1049 = phi_1122_;
                        if (_e1033.y <= 0.0031308f) {
                            phi_1133_ = (_e1033.y * 12.92f);
                        } else {
                            phi_1133_ = ((1.055f * pow(max(_e1033.y, 0f), 0.41666666f)) - 0.055f);
                        }
                        let _e1058 = phi_1133_;
                        if (_e1033.z <= 0.0031308f) {
                            phi_1144_ = (_e1033.z * 12.92f);
                        } else {
                            phi_1144_ = ((1.055f * pow(max(_e1033.z, 0f), 0.41666666f)) - 0.055f);
                        }
                        let _e1067 = phi_1144_;
                        let _e1075 = clamp((vec4<f32>(_e1049, _e1058, _e1067, _e1033.w).xyz + vec3(((fract((52.982918f * fract(dot(_e138, vec2<f32>(0.06711056f, 0.00583715f))))) - 0.5f) * _e1035))), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                        if (_e1075.x <= 0.04045f) {
                            phi_1163_ = (_e1075.x * 0.07739938f);
                        } else {
                            phi_1163_ = pow(max(((_e1075.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                        }
                        let _e1084 = phi_1163_;
                        if (_e1075.y <= 0.04045f) {
                            phi_1174_ = (_e1075.y * 0.07739938f);
                        } else {
                            phi_1174_ = pow(max(((_e1075.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                        }
                        let _e1093 = phi_1174_;
                        if (_e1075.z <= 0.04045f) {
                            phi_1185_ = (_e1075.z * 0.07739938f);
                        } else {
                            phi_1185_ = pow(max(((_e1075.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                        }
                        let _e1102 = phi_1185_;
                        phi_1187_ = vec4<f32>(_e1084, _e1093, _e1102, _e1033.w);
                    }
                    let _e1105 = phi_1187_;
                    switch bitcast<i32>(0u) {
                        default: {
                            if (_e740.x > 0f) {
                                phi_1199_ = _e141.zy;
                            } else {
                                phi_1199_ = _e141.wx;
                            }
                            let _e1114 = phi_1199_;
                            if (_e740.y > 0f) {
                                phi_1207_ = _e1114.x;
                            } else {
                                phi_1207_ = _e1114.y;
                            }
                            let _e1120 = phi_1207_;
                            let _e1125 = max(min(_e1120, min(_e737.x, _e737.y)), 0f);
                            let _e1129 = ((abs(_e740) - _e737) + vec2(_e1125));
                            phi_1220_ = false;
                            if ((_e150 & 32u) != 0u) {
                                phi_1220_ = (_e1125 > 0f);
                            }
                            let _e1132 = phi_1220_;
                            if _e1132 {
                                let _e1133 = max(_e1129, vec2<f32>(0f, 0f));
                                let _e1134 = (_e1133 * _e1133);
                                let _e1136 = sqrt(length(_e1134));
                                if (_e1136 > 0.0001f) {
                                    phi_1236_ = (length((_e1134 * _e1133)) / ((_e1136 * _e1136) * _e1136));
                                } else {
                                    phi_1236_ = 1f;
                                }
                                let _e1144 = phi_1236_;
                                phi_1253_ = (((min(max(_e1129.x, _e1129.y), 0f) + _e1136) - _e1125) / max(_e1144, 0.0001f));
                                break;
                            }
                            phi_1253_ = ((min(max(_e1129.x, _e1129.y), 0f) + length(max(_e1129, vec2<f32>(0f, 0f)))) - _e1125);
                            break;
                        }
                    }
                    let _e1162 = phi_1253_;
                    phi_1719_ = (vec4<f32>(_e1105.x, _e1105.y, _e1105.z, 1f) * (_e1105.w * clamp((0.5f - _e1162), 0f, 1f)));
                } else {
                    if (_e148 == 6u) {
                        let _e1173 = (_e138 - _e738);
                        let _e1175 = (_e1173 - _e145.xy);
                        let _e1177 = invarTEXCOORD7_1[2i];
                        let _e1178 = max(_e1177, 2f);
                        let _e1180 = invarTEXCOORD7_1[3i];
                        let _e1181 = max(_e1180, 4f);
                        let _e1183 = invarTEXCOORD8_1[2i];
                        let _e1186 = invarTEXCOORD8_1[3i];
                        let _e1204 = (_e1175 - (floor(((_e1175 / vec2(_e1181)) + vec2<f32>(0.5f, 0.5f))) * _e1181));
                        let _e1214 = invarTEXCOORD5_1[0i];
                        let _e1219 = invarTEXCOORD5_1[1i];
                        let _e1231 = invarTEXCOORD4_1[3i];
                        let _e1239 = invarTEXCOORD6_1[3i];
                        let _e1243 = (vec4<f32>(_e144.x, _e144.y, _e144.z, 1f) * clamp((_e1239 * max(clamp((0.85f - min(abs(_e1204.x), abs(_e1204.y))), 0f, 1f), (clamp((1.1f - min(abs((_e1173.x - _e1214)), abs((_e1173.y - _e1219)))), 0f, 1f) * 0.65f))), 0f, 1f));
                        phi_1718_ = (_e1243 + ((vec4<f32>(_e142.x, _e142.y, _e142.z, 1f) * (_e1231 * (clamp((0.5f - (length((_e1175 - (floor(((_e1175 / vec2(_e1178)) + vec2<f32>(0.5f, 0.5f))) * _e1178))) - max(_e1183, 0.5f))), 0f, 1f) * clamp(_e1186, 0f, 1f)))) * (1f - _e1243.w)));
                    } else {
                        if (_e148 == 7u) {
                            let _e1251 = (_e738 + (_e145.xy * _e736));
                            let _e1254 = (_e738 + (_e145.zw * _e736));
                            let _e1257 = (_e738 + (_e141.xy * _e736));
                            switch bitcast<i32>(0u) {
                                default: {
                                    let _e1259 = (_e1254 - _e1251);
                                    let _e1262 = ((_e1251 - (_e1254 * 2f)) + _e1257);
                                    let _e1263 = dot(_e1262, _e1262);
                                    if (_e1263 < 0.01f) {
                                        let _e1265 = (_e1257 - _e1251);
                                        let _e1271 = clamp((dot((_e138 - _e1251), _e1265) / max(dot(_e1265, _e1265), 0.0001f)), 0f, 1f);
                                        phi_1480_ = vec2<f32>(length((_e138 - mix(_e1251, _e1257, vec2(_e1271)))), _e1271);
                                        break;
                                    }
                                    let _e1277 = (_e1259 * 2f);
                                    let _e1278 = (_e1251 - _e138);
                                    let _e1279 = (1f / _e1263);
                                    let _e1281 = (_e1279 * dot(_e1259, _e1262));
                                    let _e1286 = (_e1279 * ((2f * dot(_e1259, _e1259)) + dot(_e1278, _e1262)));
                                    let _e1291 = ((_e1286 * 0.33333334f) - (_e1281 * _e1281));
                                    let _e1298 = ((_e1281 * (((2f * _e1281) * _e1281) - _e1286)) + (_e1279 * dot(_e1278, _e1259)));
                                    let _e1301 = ((_e1298 * _e1298) + (4f * ((_e1291 * _e1291) * _e1291)));
                                    if (_e1301 >= 0f) {
                                        let _e1303 = sqrt(_e1301);
                                        let _e1308 = ((vec2<f32>(_e1303, -(_e1303)) - vec2(_e1298)) * 0.5f);
                                        let _e1315 = (vec2<f32>(vec2<i32>(sign(_e1308))) * pow(max(abs(_e1308), vec2<f32>(0.000000000001f, 0.000000000001f)), vec2<f32>(0.33333334f, 0.33333334f)));
                                        let _e1320 = clamp(((_e1315.x + _e1315.y) - _e1281), 0f, 1f);
                                        let _e1324 = (_e1278 + ((_e1277 + (_e1262 * _e1320)) * _e1320));
                                        phi_1475_ = _e1320;
                                        phi_1476_ = dot(_e1324, _e1324);
                                    } else {
                                        let _e1328 = sqrt(max(-(_e1291), 0.00000001f));
                                        let _e1335 = (acos(clamp((_e1298 / (((-2f * _e1328) * _e1328) * _e1328)), -1f, 1f)) * 0.33333334f);
                                        let _e1336 = cos(_e1335);
                                        let _e1337 = sin(_e1335);
                                        let _e1347 = clamp(((vec4<f32>((_e1336 + _e1336), ((_e1337 * -1.7320508f) - _e1336), ((_e1337 * 1.7320508f) - _e1336), 0f) * _e1328) - vec4(_e1281)), vec4<f32>(0f, 0f, 0f, 0f), vec4<f32>(1f, 1f, 1f, 1f));
                                        let _e1352 = (_e1278 + ((_e1277 + (_e1262 * _e1347.x)) * _e1347.x));
                                        let _e1357 = (_e1278 + ((_e1277 + (_e1262 * _e1347.y)) * _e1347.y));
                                        let _e1362 = (_e1278 + ((_e1277 + (_e1262 * _e1347.z)) * _e1347.z));
                                        let _e1363 = dot(_e1352, _e1352);
                                        let _e1364 = dot(_e1357, _e1357);
                                        let _e1365 = dot(_e1362, _e1362);
                                        let _e1366 = (_e1364 < _e1363);
                                        let _e1368 = select(_e1363, _e1364, _e1366);
                                        let _e1369 = (_e1365 < _e1368);
                                        phi_1475_ = select(select(_e1347.x, _e1347.y, _e1366), _e1347.z, _e1369);
                                        phi_1476_ = select(_e1368, _e1365, _e1369);
                                    }
                                    let _e1373 = phi_1475_;
                                    let _e1375 = phi_1476_;
                                    phi_1480_ = vec2<f32>(sqrt(max(_e1375, 0f)), _e1373);
                                    break;
                                }
                            }
                            let _e1380 = phi_1480_;
                            let _e1384 = invarTEXCOORD8_1[2i];
                            let _e1387 = invarTEXCOORD8_1[3i];
                            let _e1388 = (_e1380.x - max(_e1384, 0.5f));
                            let _e1392 = mix(_e142, _e143, vec4(_e1380.y));
                            let _e1399 = (vec4<f32>(_e1392.x, _e1392.y, _e1392.z, 1f) * (_e1392.w * clamp((0.5f - _e1388), 0f, 1f)));
                            phi_1506_ = false;
                            if (_e1387 > 0.25f) {
                                let _e1402 = invarTEXCOORD6_1[3i];
                                phi_1506_ = (_e1402 > 0f);
                            }
                            let _e1405 = phi_1506_;
                            phi_1525_ = vec4<f32>(0f, 0f, 0f, 0f);
                            if _e1405 {
                                let _e1406 = max(_e1388, 0f);
                                let _e1419 = invarTEXCOORD6_1[3i];
                                phi_1525_ = (vec4<f32>(_e144.x, _e144.y, _e144.z, 1f) * (_e1419 * exp((-((_e1406 * _e1406)) / max(((0.35f * _e1387) * _e1387), 1f)))));
                            }
                            let _e1423 = phi_1525_;
                            phi_1717_ = (_e1399 + (_e1423 * (1f - _e1399.w)));
                        } else {
                            let _e1429 = invarTEXCOORD7_1[0i];
                            let _e1431 = invarTEXCOORD7_1[1i];
                            let _e1432 = abs(_e1431);
                            let _e1434 = invarTEXCOORD7_1[2i];
                            let _e1435 = max(_e1434, 0.5f);
                            let _e1437 = invarTEXCOORD7_1[3i];
                            let _e1438 = max(_e1437, 0.5f);
                            let _e1440 = invarTEXCOORD8_1[3i];
                            phi_1548_ = true;
                            if (_e1432 < 0.0001f) {
                                phi_1548_ = ((_e150 & 32u) != 0u);
                            }
                            let _e1445 = phi_1548_;
                            phi_1716_ = vec4<f32>(0f, 0f, 0f, 0f);
                            if _e1445 {
                                let _e1447 = (_e1429 + (0.5f * _e1431));
                                let _e1448 = cos(_e1447);
                                let _e1449 = sin(_e1447);
                                let _e1450 = vec2<f32>(_e1448, _e1449);
                                let _e1453 = dot(_e740, _e1450);
                                let _e1454 = dot(_e740, vec2<f32>(-(_e1449), _e1448));
                                let _e1455 = (_e1432 >= 6.283f);
                                if _e1455 {
                                    phi_1627_ = (abs((length(_e740) - _e1435)) - _e1438);
                                } else {
                                    if (_e1432 < 0.0001f) {
                                        phi_1626_ = (length((_e740 - (_e1450 * _e1435))) - _e1438);
                                    } else {
                                        let _e1465 = (0.5f * _e1432);
                                        let _e1466 = abs(_e1454);
                                        let _e1467 = vec2<f32>(_e1466, _e1453);
                                        let _e1468 = sin(_e1465);
                                        let _e1469 = cos(_e1465);
                                        let _e1470 = vec2<f32>(_e1468, _e1469);
                                        if ((_e1469 * _e1466) <= (_e1468 * _e1453)) {
                                            let _e1477 = (abs((length(_e1467) - _e1435)) - _e1438);
                                            phi_1606_ = _e1477;
                                            if ((_e150 & 32u) == 0u) {
                                                phi_1606_ = max(_e1477, -(length((_e1467 - (_e1470 * clamp(dot(_e1467, _e1470), max((_e1435 - _e1438), 0f), (_e1435 + _e1438)))))));
                                            }
                                            let _e1491 = phi_1606_;
                                            phi_1625_ = _e1491;
                                        } else {
                                            if ((_e150 & 32u) != 0u) {
                                                phi_1624_ = (length((_e1467 - (_e1470 * _e1435))) - _e1438);
                                            } else {
                                                phi_1624_ = length((_e1467 - (_e1470 * clamp(dot(_e1467, _e1470), max((_e1435 - _e1438), 0f), (_e1435 + _e1438)))));
                                            }
                                            let _e1507 = phi_1624_;
                                            phi_1625_ = _e1507;
                                        }
                                        let _e1509 = phi_1625_;
                                        phi_1626_ = _e1509;
                                    }
                                    let _e1511 = phi_1626_;
                                    phi_1627_ = _e1511;
                                }
                                let _e1513 = phi_1627_;
                                phi_1674_ = 0f;
                                if (_e1432 >= 0.0001f) {
                                    if _e1455 {
                                        let _e1515 = cos(_e1429);
                                        let _e1516 = sin(_e1429);
                                        if (length(_e740) > 0.0001f) {
                                            phi_1647_ = atan2(dot(_e740, vec2<f32>(-(_e1516), _e1515)), dot(_e740, vec2<f32>(_e1515, _e1516)));
                                        } else {
                                            phi_1647_ = 0f;
                                        }
                                        let _e1526 = phi_1647_;
                                        if (_e1431 >= 0f) {
                                            phi_1653_ = _e1526;
                                        } else {
                                            phi_1653_ = -(_e1526);
                                        }
                                        let _e1530 = phi_1653_;
                                        phi_1658_ = _e1530;
                                        if (_e1530 < 0f) {
                                            phi_1658_ = (_e1530 + 6.2831855f);
                                        }
                                        let _e1534 = phi_1658_;
                                        phi_1673_ = clamp((_e1534 / _e1432), 0f, 1f);
                                    } else {
                                        if ((abs(_e1453) + abs(_e1454)) > 0.0001f) {
                                            phi_1669_ = atan2(_e1454, _e1453);
                                        } else {
                                            phi_1669_ = 0f;
                                        }
                                        let _e1543 = phi_1669_;
                                        phi_1673_ = clamp((0.5f + (_e1543 / _e1431)), 0f, 1f);
                                    }
                                    let _e1548 = phi_1673_;
                                    phi_1674_ = _e1548;
                                }
                                let _e1550 = phi_1674_;
                                let _e1554 = mix(_e142, _e143, vec4(_e1550));
                                let _e1561 = (vec4<f32>(_e1554.x, _e1554.y, _e1554.z, 1f) * (_e1554.w * clamp((0.5f - _e1513), 0f, 1f)));
                                phi_1692_ = false;
                                if (_e1440 > 0.25f) {
                                    let _e1564 = invarTEXCOORD6_1[3i];
                                    phi_1692_ = (_e1564 > 0f);
                                }
                                let _e1567 = phi_1692_;
                                phi_1711_ = vec4<f32>(0f, 0f, 0f, 0f);
                                if _e1567 {
                                    let _e1568 = max(_e1513, 0f);
                                    let _e1581 = invarTEXCOORD6_1[3i];
                                    phi_1711_ = (vec4<f32>(_e144.x, _e144.y, _e144.z, 1f) * (_e1581 * exp((-((_e1568 * _e1568)) / max(((0.35f * _e1440) * _e1440), 1f)))));
                                }
                                let _e1585 = phi_1711_;
                                phi_1716_ = (_e1561 + (_e1585 * (1f - _e1561.w)));
                            }
                            let _e1591 = phi_1716_;
                            phi_1717_ = _e1591;
                        }
                        let _e1593 = phi_1717_;
                        phi_1718_ = _e1593;
                    }
                    let _e1595 = phi_1718_;
                    phi_1719_ = _e1595;
                }
                let _e1597 = phi_1719_;
                phi_1720_ = _e1597;
            }
            let _e1599 = phi_1720_;
            let _e1600 = (_e1599 * _e733);
            phi_1728_ = false;
            if ((_e150 & 2147483648u) != 0u) {
                phi_1728_ = (_e1600.w > 0.00001f);
            }
            let _e1606 = phi_1728_;
            phi_1772_ = _e1600;
            if _e1606 {
                let _e1611 = clamp((_e1600.xyz / vec3(_e1600.w)), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                if (_e1611.x <= 0.0031308f) {
                    phi_1746_ = (_e1611.x * 12.92f);
                } else {
                    phi_1746_ = ((1.055f * pow(max(_e1611.x, 0f), 0.41666666f)) - 0.055f);
                }
                let _e1620 = phi_1746_;
                if (_e1611.y <= 0.0031308f) {
                    phi_1757_ = (_e1611.y * 12.92f);
                } else {
                    phi_1757_ = ((1.055f * pow(max(_e1611.y, 0f), 0.41666666f)) - 0.055f);
                }
                let _e1629 = phi_1757_;
                if (_e1611.z <= 0.0031308f) {
                    phi_1768_ = (_e1611.z * 12.92f);
                } else {
                    phi_1768_ = ((1.055f * pow(max(_e1611.z, 0f), 0.41666666f)) - 0.055f);
                }
                let _e1638 = phi_1768_;
                let _e1640 = (vec3<f32>(_e1620, _e1629, _e1638) * _e1600.w);
                phi_1772_ = vec4<f32>(_e1640.x, _e1640.y, _e1640.z, _e1600.w);
            }
            let _e1647 = phi_1772_;
            phi_1773_ = _e1647;
            break;
        }
    }
    let _e1649 = phi_1773_;
    outvarSV_Target0_ = _e1649;
    return;
}

@fragment
fn ps_main(@location(0) invarTEXCOORD0_: vec2<f32>, @location(1) @interpolate(flat) invarTEXCOORD1_: vec4<f32>, @location(2) @interpolate(flat) invarTEXCOORD2_: vec4<f32>, @location(3) @interpolate(flat) invarTEXCOORD3_: vec4<f32>, @location(4) @interpolate(flat) invarTEXCOORD4_: vec4<f32>, @location(5) @interpolate(flat) invarTEXCOORD5_: vec4<f32>, @location(6) @interpolate(flat) invarTEXCOORD6_: vec4<f32>, @location(7) @interpolate(flat) invarTEXCOORD7_: vec4<f32>, @location(8) @interpolate(flat) invarTEXCOORD8_: vec4<f32>, @location(9) @interpolate(flat) invarTEXCOORD9_: vec4<u32>) -> @location(0) vec4<f32> {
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
