// HLSL source SHA-256 2916fa2e41d13103da17afc62bbf6c82de72cfd7d4e20d751a9ce3f8a4398df4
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
    var phi_200_: bool;
    var phi_216_: vec2<f32>;
    var phi_224_: f32;
    var phi_237_: bool;
    var phi_253_: f32;
    var phi_270_: f32;
    var phi_276_: f32;
    var phi_280_: f32;
    var phi_283_: f32;
    var phi_285_: u32;
    var phi_323_: vec2<f32>;
    var phi_331_: f32;
    var phi_344_: bool;
    var phi_360_: f32;
    var phi_377_: f32;
    var phi_383_: f32;
    var phi_454_: f32;
    var phi_466_: f32;
    var phi_476_: f32;
    var phi_488_: f32;
    var phi_576_: f32;
    var phi_602_: f32;
    var phi_616_: f32;
    var phi_617_: f32;
    var phi_621_: f32;
    var phi_281_: f32;
    var phi_284_: f32;
    var local: f32;
    var local_1: f32;
    var phi_650_: vec2<f32>;
    var phi_658_: f32;
    var phi_671_: bool;
    var phi_687_: f32;
    var phi_704_: f32;
    var local_2: f32;
    var local_3: f32;
    var local_4: f32;
    var local_5: f32;
    var phi_735_: f32;
    var phi_758_: f32;
    var local_6: f32;
    var local_7: f32;
    var phi_803_: vec4<f32>;
    var phi_824_: vec2<f32>;
    var phi_877_: vec4<f32>;
    var phi_878_: vec4<f32>;
    var phi_879_: vec4<f32>;
    var phi_880_: vec4<f32>;
    var phi_914_: vec4<f32>;
    var phi_934_: f32;
    var phi_945_: f32;
    var phi_956_: f32;
    var phi_975_: f32;
    var phi_986_: f32;
    var phi_997_: f32;
    var phi_999_: vec4<f32>;
    var phi_1011_: vec2<f32>;
    var phi_1019_: f32;
    var phi_1032_: bool;
    var phi_1048_: f32;
    var phi_1065_: f32;
    var phi_1287_: f32;
    var phi_1288_: f32;
    var phi_1292_: vec2<f32>;
    var phi_1318_: bool;
    var phi_1337_: vec4<f32>;
    var phi_1360_: bool;
    var phi_1418_: f32;
    var phi_1436_: f32;
    var phi_1437_: f32;
    var phi_1438_: f32;
    var phi_1439_: f32;
    var phi_1459_: f32;
    var phi_1465_: f32;
    var phi_1470_: f32;
    var phi_1481_: f32;
    var phi_1485_: f32;
    var phi_1486_: f32;
    var phi_1504_: bool;
    var phi_1523_: vec4<f32>;
    var phi_1528_: vec4<f32>;
    var phi_1529_: vec4<f32>;
    var phi_1530_: vec4<f32>;
    var phi_1531_: vec4<f32>;
    var phi_1532_: vec4<f32>;
    var phi_1540_: bool;
    var phi_1558_: f32;
    var phi_1569_: f32;
    var phi_1580_: f32;
    var phi_1584_: vec4<f32>;
    var phi_1585_: vec4<f32>;
    var local_8: f32;
    var local_9: f32;
    var local_10: u32;

    let _e134 = invarTEXCOORD0_1;
    let _e135 = invarTEXCOORD1_1;
    let _e136 = invarTEXCOORD2_1;
    let _e137 = invarTEXCOORD3_1;
    let _e138 = invarTEXCOORD4_1;
    let _e139 = invarTEXCOORD5_1;
    let _e140 = invarTEXCOORD6_1;
    let _e141 = invarTEXCOORD7_1;
    switch bitcast<i32>(0u) {
        default: {
            let _e144 = invarTEXCOORD9_1[0i];
            let _e146 = invarTEXCOORD9_1[1i];
            let _e148 = invarTEXCOORD9_1[3i];
            let _e149 = bitcast<f32>(_e148);
            let _e153 = invarTEXCOORD9_1[2i];
            let _e154 = _e136.zw;
            let _e155 = _e136.xy;
            let _e158 = (max((_e154 - _e155), vec2<f32>(0f, 0f)) * 0.5f);
            let _e161 = (_e134 - ((_e155 + _e154) * 0.5f));
            phi_200_ = false;
            if ((_e146 & 4u) != 0u) {
                phi_200_ = (_e149 != 0f);
            }
            let _e164 = phi_200_;
            if _e164 {
                let _e166 = vec4(abs(_e149));
                switch bitcast<i32>(0u) {
                    default: {
                        if (_e161.x > 0f) {
                            phi_216_ = _e166.zy;
                        } else {
                            phi_216_ = _e166.wx;
                        }
                        let _e174 = phi_216_;
                        if (_e161.y > 0f) {
                            phi_224_ = _e174.x;
                        } else {
                            phi_224_ = _e174.y;
                        }
                        let _e180 = phi_224_;
                        let _e185 = max(min(_e180, min(_e158.x, _e158.y)), 0f);
                        let _e189 = ((abs(_e161) - _e158) + vec2(_e185));
                        phi_237_ = false;
                        if (_e149 < 0f) {
                            phi_237_ = (_e185 > 0f);
                        }
                        let _e192 = phi_237_;
                        if _e192 {
                            let _e193 = max(_e189, vec2<f32>(0f, 0f));
                            let _e194 = (_e193 * _e193);
                            let _e196 = sqrt(length(_e194));
                            if (_e196 > 0.0001f) {
                                phi_253_ = (length((_e194 * _e193)) / ((_e196 * _e196) * _e196));
                            } else {
                                phi_253_ = 1f;
                            }
                            let _e204 = phi_253_;
                            phi_270_ = (((min(max(_e189.x, _e189.y), 0f) + _e196) - _e185) / max(_e204, 0.0001f));
                            break;
                        }
                        phi_270_ = ((min(max(_e189.x, _e189.y), 0f) + length(max(_e189, vec2<f32>(0f, 0f)))) - _e185);
                        break;
                    }
                }
                let _e222 = phi_270_;
                phi_276_ = _e222;
            } else {
                let _e224 = (abs(_e161) - _e158);
                phi_276_ = max(_e224.x, _e224.y);
            }
            let _e229 = phi_276_;
            phi_280_ = 1f;
            phi_283_ = clamp((0.5f - _e229), 0f, 1f);
            phi_285_ = _e153;
            loop {
                let _e233 = phi_280_;
                let _e235 = phi_283_;
                let _e237 = phi_285_;
                local = _e235;
                local_1 = _e233;
                if (_e237 != 0u) {
                    let _e242 = g_clip_shapes.member[_e237].bounds;
                    let _e246 = g_clip_shapes.member[_e237].radii;
                    let _e250 = g_clip_shapes.member[_e237].meta_;
                    let _e254 = g_clip_shapes.member[_e237].mask_params;
                    let _e258 = ((_e250.y >> bitcast<u32>(1u)) & 7u);
                    let _e260 = ((_e250.y & 16u) != 0u);
                    if (_e258 == 0u) {
                        let _e263 = (_e242.zw * 0.5f);
                        let _e266 = ((_e134 - _e242.xy) - _e263);
                        switch bitcast<i32>(0u) {
                            default: {
                                if (_e266.x > 0f) {
                                    phi_323_ = _e246.zy;
                                } else {
                                    phi_323_ = _e246.wx;
                                }
                                let _e275 = phi_323_;
                                if (_e266.y > 0f) {
                                    phi_331_ = _e275.x;
                                } else {
                                    phi_331_ = _e275.y;
                                }
                                let _e281 = phi_331_;
                                let _e286 = max(min(_e281, min(_e263.x, _e263.y)), 0f);
                                let _e290 = ((abs(_e266) - _e263) + vec2(_e286));
                                phi_344_ = false;
                                if ((_e250.y & 1u) != 0u) {
                                    phi_344_ = (_e286 > 0f);
                                }
                                let _e293 = phi_344_;
                                if _e293 {
                                    let _e294 = max(_e290, vec2<f32>(0f, 0f));
                                    let _e295 = (_e294 * _e294);
                                    let _e297 = sqrt(length(_e295));
                                    if (_e297 > 0.0001f) {
                                        phi_360_ = (length((_e295 * _e294)) / ((_e297 * _e297) * _e297));
                                    } else {
                                        phi_360_ = 1f;
                                    }
                                    let _e305 = phi_360_;
                                    phi_377_ = (((min(max(_e290.x, _e290.y), 0f) + _e297) - _e286) / max(_e305, 0.0001f));
                                    break;
                                }
                                phi_377_ = ((min(max(_e290.x, _e290.y), 0f) + length(max(_e290, vec2<f32>(0f, 0f)))) - _e286);
                                break;
                            }
                        }
                        let _e323 = phi_377_;
                        let _e325 = clamp((0.5f - _e323), 0f, 1f);
                        phi_383_ = _e325;
                        if _e260 {
                            phi_383_ = (1f - _e325);
                        }
                        let _e328 = phi_383_;
                        let _e346 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e250.z & 65535u)).x), ((((_e250.z & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e250.z & 1023u) << bitcast<u32>(13u))), ((_e250.z & 32767u) > 31744u)));
                        let _e348 = (_e250.z >> bitcast<u32>(16u));
                        let _e364 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e348 & 65535u)).x), ((((_e348 & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e348 & 1023u) << bitcast<u32>(13u))), ((_e348 & 32767u) > 31744u)));
                        let _e381 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e250.w & 65535u)).x), ((((_e250.w & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e250.w & 1023u) << bitcast<u32>(13u))), ((_e250.w & 32767u) > 31744u)));
                        let _e383 = (_e250.w >> bitcast<u32>(16u));
                        let _e399 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e383 & 65535u)).x), ((((_e383 & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e383 & 1023u) << bitcast<u32>(13u))), ((_e383 & 32767u) > 31744u)));
                        phi_454_ = _e233;
                        if (_e346 > 0f) {
                            let _e402 = invarTEXCOORD0_1[1i];
                            phi_454_ = (_e233 * smoothstep(0f, _e346, (_e402 - _e242.y)));
                        }
                        let _e408 = phi_454_;
                        phi_466_ = _e408;
                        if (_e364 > 0f) {
                            let _e414 = invarTEXCOORD0_1[1i];
                            phi_466_ = (_e408 * smoothstep(0f, _e364, ((_e242.y + _e242.w) - _e414)));
                        }
                        let _e419 = phi_466_;
                        phi_476_ = _e419;
                        if (_e381 > 0f) {
                            let _e422 = invarTEXCOORD0_1[0i];
                            phi_476_ = (_e419 * smoothstep(0f, _e381, (_e422 - _e242.x)));
                        }
                        let _e428 = phi_476_;
                        phi_488_ = _e428;
                        if (_e399 > 0f) {
                            let _e434 = invarTEXCOORD0_1[0i];
                            phi_488_ = (_e428 * smoothstep(0f, _e399, ((_e242.x + _e242.z) - _e434)));
                        }
                        let _e439 = phi_488_;
                        phi_281_ = _e439;
                        phi_284_ = min(_e235, _e328);
                    } else {
                        let _e458 = (_e250.z >> bitcast<u32>(16u));
                        let _e491 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e250.w & 65535u)).x), ((((_e250.w & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e250.w & 1023u) << bitcast<u32>(13u))), ((_e250.w & 32767u) > 31744u)));
                        let _e493 = (_e250.w >> bitcast<u32>(16u));
                        let _e509 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e493 & 65535u)).x), ((((_e493 & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e493 & 1023u) << bitcast<u32>(13u))), ((_e493 & 32767u) > 31744u)));
                        if (_e258 == 1u) {
                            let _e517 = clamp(((dot(_e134, _e254.xy) - _e254.z) * _e254.w), 0f, 1f);
                            switch bitcast<i32>(0u) {
                                default: {
                                    let _e519 = (_e509 - _e491);
                                    if (abs(_e519) > 0.00001f) {
                                        let _e524 = clamp(((_e517 - _e491) / _e519), 0f, 1f);
                                        phi_576_ = ((_e524 * _e524) * (3f - (2f * _e524)));
                                        break;
                                    }
                                    phi_576_ = select(0f, 1f, (_e517 >= _e491));
                                    break;
                                }
                            }
                            let _e532 = phi_576_;
                            phi_617_ = _e532;
                        } else {
                            if (_e258 == 2u) {
                                let _e538 = length(((_e134 - _e254.xy) * _e254.zw));
                                switch bitcast<i32>(0u) {
                                    default: {
                                        let _e540 = (_e509 - _e491);
                                        if (abs(_e540) > 0.00001f) {
                                            let _e545 = clamp(((_e538 - _e491) / _e540), 0f, 1f);
                                            phi_602_ = ((_e545 * _e545) * (3f - (2f * _e545)));
                                            break;
                                        }
                                        phi_602_ = select(0f, 1f, (_e538 >= _e491));
                                        break;
                                    }
                                }
                                let _e553 = phi_602_;
                                phi_616_ = _e553;
                            } else {
                                let _e563 = textureSampleLevel(g_mask_tex, g_mask_smp, mix(_e254.xy, _e254.zw, clamp(((_e134 - _e242.xy) / max(_e242.zw, vec2<f32>(0.0001f, 0.0001f))), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f))), 0f);
                                phi_616_ = (1f - _e563.w);
                            }
                            let _e567 = phi_616_;
                            phi_617_ = _e567;
                        }
                        let _e569 = phi_617_;
                        phi_621_ = _e569;
                        if _e260 {
                            phi_621_ = (1f - _e569);
                        }
                        let _e572 = phi_621_;
                        phi_281_ = (_e233 * clamp(mix(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e250.z & 65535u)).x), ((((_e250.z & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e250.z & 1023u) << bitcast<u32>(13u))), ((_e250.z & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e458 & 65535u)).x), ((((_e458 & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e458 & 1023u) << bitcast<u32>(13u))), ((_e458 & 32767u) > 31744u))), _e572), 0f, 1f));
                        phi_284_ = _e235;
                    }
                    let _e577 = phi_281_;
                    let _e579 = phi_284_;
                    local_8 = _e577;
                    local_9 = _e579;
                    local_10 = _e250.x;
                    continue;
                } else {
                    break;
                }
                continuing {
                    let _e1511 = local_8;
                    phi_280_ = _e1511;
                    let _e1514 = local_9;
                    phi_283_ = _e1514;
                    let _e1517 = local_10;
                    phi_285_ = _e1517;
                }
            }
            let _e582 = local;
            let _e584 = local_1;
            let _e585 = (_e582 * _e584);
            if (_e585 <= 0f) {
                phi_1585_ = vec4<f32>(0f, 0f, 0f, 0f);
                break;
            }
            let _e588 = max(_e135.zw, vec2<f32>(0.0001f, 0.0001f));
            let _e589 = (_e588 * 0.5f);
            let _e590 = _e135.xy;
            let _e592 = (_e134 - (_e590 + _e589));
            if (_e144 == 12u) {
                switch bitcast<i32>(0u) {
                    default: {
                        local_4 = _e592.x;
                        if (_e592.x > 0f) {
                            phi_650_ = _e137.zy;
                        } else {
                            phi_650_ = _e137.wx;
                        }
                        let _e602 = phi_650_;
                        local_2 = _e592.y;
                        local_6 = _e592.y;
                        if (_e592.y > 0f) {
                            phi_658_ = _e602.x;
                        } else {
                            phi_658_ = _e602.y;
                        }
                        let _e608 = phi_658_;
                        let _e613 = max(min(_e608, min(_e589.x, _e589.y)), 0f);
                        let _e617 = ((abs(_e592) - _e589) + vec2(_e613));
                        phi_671_ = false;
                        local_3 = _e589.y;
                        local_5 = _e589.x;
                        local_7 = _e589.y;
                        if ((_e146 & 32u) != 0u) {
                            phi_671_ = (_e613 > 0f);
                        }
                        let _e620 = phi_671_;
                        if _e620 {
                            let _e621 = max(_e617, vec2<f32>(0f, 0f));
                            let _e622 = (_e621 * _e621);
                            let _e624 = sqrt(length(_e622));
                            if (_e624 > 0.0001f) {
                                phi_687_ = (length((_e622 * _e621)) / ((_e624 * _e624) * _e624));
                            } else {
                                phi_687_ = 1f;
                            }
                            let _e632 = phi_687_;
                            phi_704_ = (((min(max(_e617.x, _e617.y), 0f) + _e624) - _e613) / max(_e632, 0.0001f));
                            break;
                        }
                        phi_704_ = ((min(max(_e617.x, _e617.y), 0f) + length(max(_e617, vec2<f32>(0f, 0f)))) - _e613);
                        break;
                    }
                }
                let _e650 = phi_704_;
                let _e652 = invarTEXCOORD7_1[2i];
                let _e654 = invarTEXCOORD8_1[1i];
                let _e655 = max(_e654, 0.5f);
                let _e664 = max((clamp((0.5f - (_e650 / _e655)), 0f, 1f) - clamp((0.5f - ((_e650 + _e652) / _e655)), 0f, 1f)), 0f);
                let _e666 = local_2;
                let _e668 = local_3;
                let _e671 = local_4;
                let _e673 = local_5;
                let _e677 = invarTEXCOORD7_1[0i];
                let _e678 = (atan2((_e666 / _e668), (_e671 / _e673)) - _e677);
                let _e681 = fract((_e678 * -0.15915494f));
                phi_735_ = _e681;
                if ((_e146 & 1u) != 0u) {
                    phi_735_ = min(_e681, fract((0.5f - (_e678 * 0.15915494f))));
                }
                let _e688 = phi_735_;
                let _e690 = invarTEXCOORD7_1[1i];
                let _e694 = clamp((1f - (_e688 / max(_e690, 0.001f))), 0f, 1f);
                let _e698 = ((_e694 * _e694) * (3f - (2f * _e694)));
                let _e700 = invarTEXCOORD7_1[3i];
                if (_e700 > 0f) {
                    phi_758_ = clamp((1f - (abs((_e650 + (0.5f * _e652))) / _e700)), 0f, 1f);
                } else {
                    phi_758_ = 0f;
                }
                let _e709 = phi_758_;
                let _e720 = invarTEXCOORD6_1[3i];
                let _e730 = invarTEXCOORD4_1[3i];
                let _e735 = ((vec4<f32>(_e140.x, _e140.y, _e140.z, 1f) * ((_e720 * _e664) * (1f - _e698))) + (vec4<f32>(_e138.x, _e138.y, _e138.z, 1f) * ((_e730 * _e698) * (_e664 + ((((_e709 * _e709) * _e709) * 0.5f) * (1f - _e664))))));
                phi_803_ = _e735;
                if ((_e146 & 2u) != 0u) {
                    let _e744 = invarTEXCOORD8_1[0i];
                    let _e747 = local_6;
                    let _e750 = local_7;
                    phi_803_ = max(_e735, vec4((((clamp((0.5f - _e650), 0f, 1f) - clamp((-0.5f - _e650), 0f, 1f)) * _e744) * clamp((-(_e747) / _e750), 0f, 1f))));
                }
                let _e757 = phi_803_;
                phi_1532_ = _e757;
            } else {
                if (_e144 == 11u) {
                    let _e761 = clamp(((_e592 + _e589) / _e588), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f));
                    let _e763 = invarTEXCOORD8_1[1i];
                    phi_824_ = _e761;
                    if (_e763 != 0f) {
                        phi_824_ = clamp((_e761 + (sin(((_e761.yx * 3.1415927f) + vec2(_e763))) * 0.12f)), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f));
                    }
                    let _e774 = phi_824_;
                    let _e776 = ((_e146 & 1u) != 0u);
                    phi_877_ = _e139;
                    phi_878_ = _e141;
                    phi_879_ = _e140;
                    phi_880_ = _e138;
                    if _e776 {
                        let _e777 = _e138.xyz;
                        let _e783 = pow(max(vec3<f32>(dot(_e777, vec3<f32>(0.41222146f, 0.53633255f, 0.051445995f)), dot(_e777, vec3<f32>(0.2119035f, 0.6806995f, 0.10739696f)), dot(_e777, vec3<f32>(0.08830246f, 0.28171885f, 0.6299787f))), vec3<f32>(0f, 0f, 0f)), vec3<f32>(0.33333334f, 0.33333334f, 0.33333334f));
                        let _e787 = vec3<f32>(dot(_e783, vec3<f32>(0.21045426f, 0.7936178f, -0.004072047f)), dot(_e783, vec3<f32>(1.9779985f, -2.4285922f, 0.4505937f)), dot(_e783, vec3<f32>(0.025904037f, 0.78277177f, -0.80867577f)));
                        let _e793 = _e140.xyz;
                        let _e799 = pow(max(vec3<f32>(dot(_e793, vec3<f32>(0.41222146f, 0.53633255f, 0.051445995f)), dot(_e793, vec3<f32>(0.2119035f, 0.6806995f, 0.10739696f)), dot(_e793, vec3<f32>(0.08830246f, 0.28171885f, 0.6299787f))), vec3<f32>(0f, 0f, 0f)), vec3<f32>(0.33333334f, 0.33333334f, 0.33333334f));
                        let _e803 = vec3<f32>(dot(_e799, vec3<f32>(0.21045426f, 0.7936178f, -0.004072047f)), dot(_e799, vec3<f32>(1.9779985f, -2.4285922f, 0.4505937f)), dot(_e799, vec3<f32>(0.025904037f, 0.78277177f, -0.80867577f)));
                        let _e809 = _e139.xyz;
                        let _e815 = pow(max(vec3<f32>(dot(_e809, vec3<f32>(0.41222146f, 0.53633255f, 0.051445995f)), dot(_e809, vec3<f32>(0.2119035f, 0.6806995f, 0.10739696f)), dot(_e809, vec3<f32>(0.08830246f, 0.28171885f, 0.6299787f))), vec3<f32>(0f, 0f, 0f)), vec3<f32>(0.33333334f, 0.33333334f, 0.33333334f));
                        let _e819 = vec3<f32>(dot(_e815, vec3<f32>(0.21045426f, 0.7936178f, -0.004072047f)), dot(_e815, vec3<f32>(1.9779985f, -2.4285922f, 0.4505937f)), dot(_e815, vec3<f32>(0.025904037f, 0.78277177f, -0.80867577f)));
                        let _e825 = _e141.xyz;
                        let _e831 = pow(max(vec3<f32>(dot(_e825, vec3<f32>(0.41222146f, 0.53633255f, 0.051445995f)), dot(_e825, vec3<f32>(0.2119035f, 0.6806995f, 0.10739696f)), dot(_e825, vec3<f32>(0.08830246f, 0.28171885f, 0.6299787f))), vec3<f32>(0f, 0f, 0f)), vec3<f32>(0.33333334f, 0.33333334f, 0.33333334f));
                        let _e835 = vec3<f32>(dot(_e831, vec3<f32>(0.21045426f, 0.7936178f, -0.004072047f)), dot(_e831, vec3<f32>(1.9779985f, -2.4285922f, 0.4505937f)), dot(_e831, vec3<f32>(0.025904037f, 0.78277177f, -0.80867577f)));
                        phi_877_ = vec4<f32>(_e819.x, _e819.y, _e819.z, _e139.w);
                        phi_878_ = vec4<f32>(_e835.x, _e835.y, _e835.z, _e141.w);
                        phi_879_ = vec4<f32>(_e803.x, _e803.y, _e803.z, _e140.w);
                        phi_880_ = vec4<f32>(_e787.x, _e787.y, _e787.z, _e138.w);
                    }
                    let _e842 = phi_877_;
                    let _e844 = phi_878_;
                    let _e846 = phi_879_;
                    let _e848 = phi_880_;
                    let _e850 = vec4(_e774.x);
                    let _e855 = mix(mix(_e848, _e846, _e850), mix(_e844, _e842, _e850), vec4(_e774.y));
                    phi_914_ = _e855;
                    if _e776 {
                        let _e871 = vec3<f32>(((_e855.x + (0.39633778f * _e855.y)) + (0.21580376f * _e855.z)), ((_e855.x - (0.105561346f * _e855.y)) - (0.06385417f * _e855.z)), ((_e855.x - (0.08948418f * _e855.y)) - (1.2914855f * _e855.z)));
                        let _e873 = ((_e871 * _e871) * _e871);
                        let _e878 = clamp(vec3<f32>(dot(_e873, vec3<f32>(4.0767417f, -3.3077116f, 0.23096994f)), dot(_e873, vec3<f32>(-1.268438f, 2.6097574f, -0.34131938f)), dot(_e873, vec3<f32>(-0.0041960864f, -0.7034186f, 1.7076147f))), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                        phi_914_ = vec4<f32>(_e878.x, _e878.y, _e878.z, _e855.w);
                    }
                    let _e885 = phi_914_;
                    let _e887 = invarTEXCOORD8_1[0i];
                    phi_999_ = _e885;
                    if (_e887 > 0f) {
                        if (_e885.x <= 0.0031308f) {
                            phi_934_ = (_e885.x * 12.92f);
                        } else {
                            phi_934_ = ((1.055f * pow(max(_e885.x, 0f), 0.41666666f)) - 0.055f);
                        }
                        let _e901 = phi_934_;
                        if (_e885.y <= 0.0031308f) {
                            phi_945_ = (_e885.y * 12.92f);
                        } else {
                            phi_945_ = ((1.055f * pow(max(_e885.y, 0f), 0.41666666f)) - 0.055f);
                        }
                        let _e910 = phi_945_;
                        if (_e885.z <= 0.0031308f) {
                            phi_956_ = (_e885.z * 12.92f);
                        } else {
                            phi_956_ = ((1.055f * pow(max(_e885.z, 0f), 0.41666666f)) - 0.055f);
                        }
                        let _e919 = phi_956_;
                        let _e927 = clamp((vec4<f32>(_e901, _e910, _e919, _e885.w).xyz + vec3(((fract((52.982918f * fract(dot(_e134, vec2<f32>(0.06711056f, 0.00583715f))))) - 0.5f) * _e887))), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                        if (_e927.x <= 0.04045f) {
                            phi_975_ = (_e927.x * 0.07739938f);
                        } else {
                            phi_975_ = pow(max(((_e927.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                        }
                        let _e936 = phi_975_;
                        if (_e927.y <= 0.04045f) {
                            phi_986_ = (_e927.y * 0.07739938f);
                        } else {
                            phi_986_ = pow(max(((_e927.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                        }
                        let _e945 = phi_986_;
                        if (_e927.z <= 0.04045f) {
                            phi_997_ = (_e927.z * 0.07739938f);
                        } else {
                            phi_997_ = pow(max(((_e927.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                        }
                        let _e954 = phi_997_;
                        phi_999_ = vec4<f32>(_e936, _e945, _e954, _e885.w);
                    }
                    let _e957 = phi_999_;
                    switch bitcast<i32>(0u) {
                        default: {
                            if (_e592.x > 0f) {
                                phi_1011_ = _e137.zy;
                            } else {
                                phi_1011_ = _e137.wx;
                            }
                            let _e966 = phi_1011_;
                            if (_e592.y > 0f) {
                                phi_1019_ = _e966.x;
                            } else {
                                phi_1019_ = _e966.y;
                            }
                            let _e972 = phi_1019_;
                            let _e977 = max(min(_e972, min(_e589.x, _e589.y)), 0f);
                            let _e981 = ((abs(_e592) - _e589) + vec2(_e977));
                            phi_1032_ = false;
                            if ((_e146 & 32u) != 0u) {
                                phi_1032_ = (_e977 > 0f);
                            }
                            let _e984 = phi_1032_;
                            if _e984 {
                                let _e985 = max(_e981, vec2<f32>(0f, 0f));
                                let _e986 = (_e985 * _e985);
                                let _e988 = sqrt(length(_e986));
                                if (_e988 > 0.0001f) {
                                    phi_1048_ = (length((_e986 * _e985)) / ((_e988 * _e988) * _e988));
                                } else {
                                    phi_1048_ = 1f;
                                }
                                let _e996 = phi_1048_;
                                phi_1065_ = (((min(max(_e981.x, _e981.y), 0f) + _e988) - _e977) / max(_e996, 0.0001f));
                                break;
                            }
                            phi_1065_ = ((min(max(_e981.x, _e981.y), 0f) + length(max(_e981, vec2<f32>(0f, 0f)))) - _e977);
                            break;
                        }
                    }
                    let _e1014 = phi_1065_;
                    phi_1531_ = (vec4<f32>(_e957.x, _e957.y, _e957.z, 1f) * (_e957.w * clamp((0.5f - _e1014), 0f, 1f)));
                } else {
                    if (_e144 == 6u) {
                        let _e1025 = (_e134 - _e590);
                        let _e1027 = (_e1025 - _e141.xy);
                        let _e1029 = invarTEXCOORD7_1[2i];
                        let _e1030 = max(_e1029, 2f);
                        let _e1032 = invarTEXCOORD7_1[3i];
                        let _e1033 = max(_e1032, 4f);
                        let _e1035 = invarTEXCOORD8_1[2i];
                        let _e1038 = invarTEXCOORD8_1[3i];
                        let _e1056 = (_e1027 - (floor(((_e1027 / vec2(_e1033)) + vec2<f32>(0.5f, 0.5f))) * _e1033));
                        let _e1066 = invarTEXCOORD5_1[0i];
                        let _e1071 = invarTEXCOORD5_1[1i];
                        let _e1083 = invarTEXCOORD4_1[3i];
                        let _e1091 = invarTEXCOORD6_1[3i];
                        let _e1095 = (vec4<f32>(_e140.x, _e140.y, _e140.z, 1f) * clamp((_e1091 * max(clamp((0.85f - min(abs(_e1056.x), abs(_e1056.y))), 0f, 1f), (clamp((1.1f - min(abs((_e1025.x - _e1066)), abs((_e1025.y - _e1071)))), 0f, 1f) * 0.65f))), 0f, 1f));
                        phi_1530_ = (_e1095 + ((vec4<f32>(_e138.x, _e138.y, _e138.z, 1f) * (_e1083 * (clamp((0.5f - (length((_e1027 - (floor(((_e1027 / vec2(_e1030)) + vec2<f32>(0.5f, 0.5f))) * _e1030))) - max(_e1035, 0.5f))), 0f, 1f) * clamp(_e1038, 0f, 1f)))) * (1f - _e1095.w)));
                    } else {
                        if (_e144 == 7u) {
                            let _e1103 = (_e590 + (_e141.xy * _e588));
                            let _e1106 = (_e590 + (_e141.zw * _e588));
                            let _e1109 = (_e590 + (_e137.xy * _e588));
                            switch bitcast<i32>(0u) {
                                default: {
                                    let _e1111 = (_e1106 - _e1103);
                                    let _e1114 = ((_e1103 - (_e1106 * 2f)) + _e1109);
                                    let _e1115 = dot(_e1114, _e1114);
                                    if (_e1115 < 0.01f) {
                                        let _e1117 = (_e1109 - _e1103);
                                        let _e1123 = clamp((dot((_e134 - _e1103), _e1117) / max(dot(_e1117, _e1117), 0.0001f)), 0f, 1f);
                                        phi_1292_ = vec2<f32>(length((_e134 - mix(_e1103, _e1109, vec2(_e1123)))), _e1123);
                                        break;
                                    }
                                    let _e1129 = (_e1111 * 2f);
                                    let _e1130 = (_e1103 - _e134);
                                    let _e1131 = (1f / _e1115);
                                    let _e1133 = (_e1131 * dot(_e1111, _e1114));
                                    let _e1138 = (_e1131 * ((2f * dot(_e1111, _e1111)) + dot(_e1130, _e1114)));
                                    let _e1143 = ((_e1138 * 0.33333334f) - (_e1133 * _e1133));
                                    let _e1150 = ((_e1133 * (((2f * _e1133) * _e1133) - _e1138)) + (_e1131 * dot(_e1130, _e1111)));
                                    let _e1153 = ((_e1150 * _e1150) + (4f * ((_e1143 * _e1143) * _e1143)));
                                    if (_e1153 >= 0f) {
                                        let _e1155 = sqrt(_e1153);
                                        let _e1160 = ((vec2<f32>(_e1155, -(_e1155)) - vec2(_e1150)) * 0.5f);
                                        let _e1167 = (vec2<f32>(vec2<i32>(sign(_e1160))) * pow(max(abs(_e1160), vec2<f32>(0.000000000001f, 0.000000000001f)), vec2<f32>(0.33333334f, 0.33333334f)));
                                        let _e1172 = clamp(((_e1167.x + _e1167.y) - _e1133), 0f, 1f);
                                        let _e1176 = (_e1130 + ((_e1129 + (_e1114 * _e1172)) * _e1172));
                                        phi_1287_ = _e1172;
                                        phi_1288_ = dot(_e1176, _e1176);
                                    } else {
                                        let _e1180 = sqrt(max(-(_e1143), 0.00000001f));
                                        let _e1187 = (acos(clamp((_e1150 / (((-2f * _e1180) * _e1180) * _e1180)), -1f, 1f)) * 0.33333334f);
                                        let _e1188 = cos(_e1187);
                                        let _e1189 = sin(_e1187);
                                        let _e1199 = clamp(((vec4<f32>((_e1188 + _e1188), ((_e1189 * -1.7320508f) - _e1188), ((_e1189 * 1.7320508f) - _e1188), 0f) * _e1180) - vec4(_e1133)), vec4<f32>(0f, 0f, 0f, 0f), vec4<f32>(1f, 1f, 1f, 1f));
                                        let _e1204 = (_e1130 + ((_e1129 + (_e1114 * _e1199.x)) * _e1199.x));
                                        let _e1209 = (_e1130 + ((_e1129 + (_e1114 * _e1199.y)) * _e1199.y));
                                        let _e1214 = (_e1130 + ((_e1129 + (_e1114 * _e1199.z)) * _e1199.z));
                                        let _e1215 = dot(_e1204, _e1204);
                                        let _e1216 = dot(_e1209, _e1209);
                                        let _e1217 = dot(_e1214, _e1214);
                                        let _e1218 = (_e1216 < _e1215);
                                        let _e1220 = select(_e1215, _e1216, _e1218);
                                        let _e1221 = (_e1217 < _e1220);
                                        phi_1287_ = select(select(_e1199.x, _e1199.y, _e1218), _e1199.z, _e1221);
                                        phi_1288_ = select(_e1220, _e1217, _e1221);
                                    }
                                    let _e1225 = phi_1287_;
                                    let _e1227 = phi_1288_;
                                    phi_1292_ = vec2<f32>(sqrt(max(_e1227, 0f)), _e1225);
                                    break;
                                }
                            }
                            let _e1232 = phi_1292_;
                            let _e1236 = invarTEXCOORD8_1[2i];
                            let _e1239 = invarTEXCOORD8_1[3i];
                            let _e1240 = (_e1232.x - max(_e1236, 0.5f));
                            let _e1244 = mix(_e138, _e139, vec4(_e1232.y));
                            let _e1251 = (vec4<f32>(_e1244.x, _e1244.y, _e1244.z, 1f) * (_e1244.w * clamp((0.5f - _e1240), 0f, 1f)));
                            phi_1318_ = false;
                            if (_e1239 > 0.25f) {
                                let _e1254 = invarTEXCOORD6_1[3i];
                                phi_1318_ = (_e1254 > 0f);
                            }
                            let _e1257 = phi_1318_;
                            phi_1337_ = vec4<f32>(0f, 0f, 0f, 0f);
                            if _e1257 {
                                let _e1258 = max(_e1240, 0f);
                                let _e1271 = invarTEXCOORD6_1[3i];
                                phi_1337_ = (vec4<f32>(_e140.x, _e140.y, _e140.z, 1f) * (_e1271 * exp((-((_e1258 * _e1258)) / max(((0.35f * _e1239) * _e1239), 1f)))));
                            }
                            let _e1275 = phi_1337_;
                            phi_1529_ = (_e1251 + (_e1275 * (1f - _e1251.w)));
                        } else {
                            let _e1281 = invarTEXCOORD7_1[0i];
                            let _e1283 = invarTEXCOORD7_1[1i];
                            let _e1284 = abs(_e1283);
                            let _e1286 = invarTEXCOORD7_1[2i];
                            let _e1287 = max(_e1286, 0.5f);
                            let _e1289 = invarTEXCOORD7_1[3i];
                            let _e1290 = max(_e1289, 0.5f);
                            let _e1292 = invarTEXCOORD8_1[3i];
                            phi_1360_ = true;
                            if (_e1284 < 0.0001f) {
                                phi_1360_ = ((_e146 & 32u) != 0u);
                            }
                            let _e1297 = phi_1360_;
                            phi_1528_ = vec4<f32>(0f, 0f, 0f, 0f);
                            if _e1297 {
                                let _e1299 = (_e1281 + (0.5f * _e1283));
                                let _e1300 = cos(_e1299);
                                let _e1301 = sin(_e1299);
                                let _e1302 = vec2<f32>(_e1300, _e1301);
                                let _e1305 = dot(_e592, _e1302);
                                let _e1306 = dot(_e592, vec2<f32>(-(_e1301), _e1300));
                                let _e1307 = (_e1284 >= 6.283f);
                                if _e1307 {
                                    phi_1439_ = (abs((length(_e592) - _e1287)) - _e1290);
                                } else {
                                    if (_e1284 < 0.0001f) {
                                        phi_1438_ = (length((_e592 - (_e1302 * _e1287))) - _e1290);
                                    } else {
                                        let _e1317 = (0.5f * _e1284);
                                        let _e1318 = abs(_e1306);
                                        let _e1319 = vec2<f32>(_e1318, _e1305);
                                        let _e1320 = sin(_e1317);
                                        let _e1321 = cos(_e1317);
                                        let _e1322 = vec2<f32>(_e1320, _e1321);
                                        if ((_e1321 * _e1318) <= (_e1320 * _e1305)) {
                                            let _e1329 = (abs((length(_e1319) - _e1287)) - _e1290);
                                            phi_1418_ = _e1329;
                                            if ((_e146 & 32u) == 0u) {
                                                phi_1418_ = max(_e1329, -(length((_e1319 - (_e1322 * clamp(dot(_e1319, _e1322), max((_e1287 - _e1290), 0f), (_e1287 + _e1290)))))));
                                            }
                                            let _e1343 = phi_1418_;
                                            phi_1437_ = _e1343;
                                        } else {
                                            if ((_e146 & 32u) != 0u) {
                                                phi_1436_ = (length((_e1319 - (_e1322 * _e1287))) - _e1290);
                                            } else {
                                                phi_1436_ = length((_e1319 - (_e1322 * clamp(dot(_e1319, _e1322), max((_e1287 - _e1290), 0f), (_e1287 + _e1290)))));
                                            }
                                            let _e1359 = phi_1436_;
                                            phi_1437_ = _e1359;
                                        }
                                        let _e1361 = phi_1437_;
                                        phi_1438_ = _e1361;
                                    }
                                    let _e1363 = phi_1438_;
                                    phi_1439_ = _e1363;
                                }
                                let _e1365 = phi_1439_;
                                phi_1486_ = 0f;
                                if (_e1284 >= 0.0001f) {
                                    if _e1307 {
                                        let _e1367 = cos(_e1281);
                                        let _e1368 = sin(_e1281);
                                        if (length(_e592) > 0.0001f) {
                                            phi_1459_ = atan2(dot(_e592, vec2<f32>(-(_e1368), _e1367)), dot(_e592, vec2<f32>(_e1367, _e1368)));
                                        } else {
                                            phi_1459_ = 0f;
                                        }
                                        let _e1378 = phi_1459_;
                                        if (_e1283 >= 0f) {
                                            phi_1465_ = _e1378;
                                        } else {
                                            phi_1465_ = -(_e1378);
                                        }
                                        let _e1382 = phi_1465_;
                                        phi_1470_ = _e1382;
                                        if (_e1382 < 0f) {
                                            phi_1470_ = (_e1382 + 6.2831855f);
                                        }
                                        let _e1386 = phi_1470_;
                                        phi_1485_ = clamp((_e1386 / _e1284), 0f, 1f);
                                    } else {
                                        if ((abs(_e1305) + abs(_e1306)) > 0.0001f) {
                                            phi_1481_ = atan2(_e1306, _e1305);
                                        } else {
                                            phi_1481_ = 0f;
                                        }
                                        let _e1395 = phi_1481_;
                                        phi_1485_ = clamp((0.5f + (_e1395 / _e1283)), 0f, 1f);
                                    }
                                    let _e1400 = phi_1485_;
                                    phi_1486_ = _e1400;
                                }
                                let _e1402 = phi_1486_;
                                let _e1406 = mix(_e138, _e139, vec4(_e1402));
                                let _e1413 = (vec4<f32>(_e1406.x, _e1406.y, _e1406.z, 1f) * (_e1406.w * clamp((0.5f - _e1365), 0f, 1f)));
                                phi_1504_ = false;
                                if (_e1292 > 0.25f) {
                                    let _e1416 = invarTEXCOORD6_1[3i];
                                    phi_1504_ = (_e1416 > 0f);
                                }
                                let _e1419 = phi_1504_;
                                phi_1523_ = vec4<f32>(0f, 0f, 0f, 0f);
                                if _e1419 {
                                    let _e1420 = max(_e1365, 0f);
                                    let _e1433 = invarTEXCOORD6_1[3i];
                                    phi_1523_ = (vec4<f32>(_e140.x, _e140.y, _e140.z, 1f) * (_e1433 * exp((-((_e1420 * _e1420)) / max(((0.35f * _e1292) * _e1292), 1f)))));
                                }
                                let _e1437 = phi_1523_;
                                phi_1528_ = (_e1413 + (_e1437 * (1f - _e1413.w)));
                            }
                            let _e1443 = phi_1528_;
                            phi_1529_ = _e1443;
                        }
                        let _e1445 = phi_1529_;
                        phi_1530_ = _e1445;
                    }
                    let _e1447 = phi_1530_;
                    phi_1531_ = _e1447;
                }
                let _e1449 = phi_1531_;
                phi_1532_ = _e1449;
            }
            let _e1451 = phi_1532_;
            let _e1452 = (_e1451 * _e585);
            phi_1540_ = false;
            if ((_e146 & 2147483648u) != 0u) {
                phi_1540_ = (_e1452.w > 0.00001f);
            }
            let _e1458 = phi_1540_;
            phi_1584_ = _e1452;
            if _e1458 {
                let _e1463 = clamp((_e1452.xyz / vec3(_e1452.w)), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                if (_e1463.x <= 0.0031308f) {
                    phi_1558_ = (_e1463.x * 12.92f);
                } else {
                    phi_1558_ = ((1.055f * pow(max(_e1463.x, 0f), 0.41666666f)) - 0.055f);
                }
                let _e1472 = phi_1558_;
                if (_e1463.y <= 0.0031308f) {
                    phi_1569_ = (_e1463.y * 12.92f);
                } else {
                    phi_1569_ = ((1.055f * pow(max(_e1463.y, 0f), 0.41666666f)) - 0.055f);
                }
                let _e1481 = phi_1569_;
                if (_e1463.z <= 0.0031308f) {
                    phi_1580_ = (_e1463.z * 12.92f);
                } else {
                    phi_1580_ = ((1.055f * pow(max(_e1463.z, 0f), 0.41666666f)) - 0.055f);
                }
                let _e1490 = phi_1580_;
                let _e1492 = (vec3<f32>(_e1472, _e1481, _e1490) * _e1452.w);
                phi_1584_ = vec4<f32>(_e1492.x, _e1492.y, _e1492.z, _e1452.w);
            }
            let _e1499 = phi_1584_;
            phi_1585_ = _e1499;
            break;
        }
    }
    let _e1501 = phi_1585_;
    outvarSV_Target0_ = _e1501;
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
