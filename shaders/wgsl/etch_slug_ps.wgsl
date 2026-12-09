// HLSL source SHA-256 664adbb6159a2833b0de7b0a759c468518b6980a42d86b3c652923766bbb3427
struct ClipShapeGpu {
    bounds: vec4<f32>,
    radii: vec4<f32>,
    meta_: vec4<u32>,
    mask_params: vec4<f32>,
}

struct typeStructuredBufferClipShapeGpu {
    member: array<ClipShapeGpu>,
}

struct typeStructuredBufferv4uint {
    member: array<vec4<u32>>,
}

struct typeStructuredBufferv2uint {
    member: array<vec2<u32>>,
}

@group(2) @binding(0)
var g_mask_tex: texture_2d<f32>;
@group(2) @binding(1)
var g_mask_smp: sampler;
@group(2) @binding(2)
var<storage> g_clip_shapes: typeStructuredBufferClipShapeGpu;
@group(2) @binding(3)
var<storage> g_slug_curves: typeStructuredBufferv4uint;
@group(2) @binding(4)
var<storage> g_slug_bands: typeStructuredBufferv2uint;
var<private> invarTEXCOORD0_1: vec2<f32>;
var<private> invarTEXCOORD1_1: vec4<f32>;
var<private> invarTEXCOORD2_1: vec4<f32>;
var<private> invarTEXCOORD3_1: vec4<f32>;
var<private> invarTEXCOORD4_1: vec4<f32>;
var<private> invarTEXCOORD5_1: vec4<f32>;
var<private> invarTEXCOORD6_1: vec4<u32>;
var<private> invarTEXCOORD7_1: vec2<f32>;
var<private> invarTEXCOORD8_1: vec2<u32>;
var<private> outvarSV_Target0_: vec4<f32>;

fn ps_main_1() {
    var kRgss: array<vec2<f32>, 4>;
    var phi_184_: bool;
    var phi_205_: vec2<f32>;
    var phi_213_: f32;
    var phi_226_: bool;
    var phi_242_: f32;
    var phi_259_: f32;
    var phi_260_: f32;
    var phi_264_: f32;
    var phi_267_: f32;
    var phi_269_: u32;
    var phi_314_: f32;
    var phi_328_: f32;
    var phi_352_: f32;
    var phi_366_: f32;
    var phi_390_: f32;
    var phi_404_: f32;
    var phi_428_: f32;
    var phi_442_: f32;
    var phi_485_: f32;
    var phi_486_: f32;
    var phi_510_: f32;
    var phi_511_: f32;
    var phi_515_: f32;
    var phi_535_: vec2<f32>;
    var phi_543_: f32;
    var phi_556_: bool;
    var phi_572_: f32;
    var phi_589_: f32;
    var phi_595_: f32;
    var phi_620_: f32;
    var phi_634_: f32;
    var phi_658_: f32;
    var phi_672_: f32;
    var phi_696_: f32;
    var phi_710_: f32;
    var phi_734_: f32;
    var phi_748_: f32;
    var phi_758_: f32;
    var phi_770_: f32;
    var phi_780_: f32;
    var phi_792_: f32;
    var phi_265_: f32;
    var phi_268_: f32;
    var local: f32;
    var local_1: f32;
    var phi_805_: bool;
    var phi_821_: f32;
    var phi_835_: vec2<f32>;
    var phi_846_: f32;
    var phi_849_: u32;
    var phi_861_: vec2<f32>;
    var phi_875_: bool;
    var phi_900_: f32;
    var phi_903_: f32;
    var phi_905_: u32;
    var phi_940_: f32;
    var phi_954_: f32;
    var phi_978_: f32;
    var phi_992_: f32;
    var phi_1018_: f32;
    var phi_1032_: f32;
    var phi_1056_: f32;
    var phi_1070_: f32;
    var phi_1096_: f32;
    var phi_1110_: f32;
    var phi_1134_: f32;
    var phi_1148_: f32;
    var phi_1215_: f32;
    var phi_1216_: f32;
    var phi_1217_: f32;
    var phi_1244_: f32;
    var phi_1245_: f32;
    var phi_1258_: f32;
    var phi_1259_: f32;
    var phi_901_: f32;
    var phi_904_: f32;
    var phi_1269_: f32;
    var phi_1272_: f32;
    var phi_1274_: u32;
    var phi_1309_: f32;
    var phi_1323_: f32;
    var phi_1347_: f32;
    var phi_1361_: f32;
    var phi_1387_: f32;
    var phi_1401_: f32;
    var phi_1425_: f32;
    var phi_1439_: f32;
    var phi_1465_: f32;
    var phi_1479_: f32;
    var phi_1503_: f32;
    var phi_1517_: f32;
    var phi_1584_: f32;
    var phi_1585_: f32;
    var phi_1586_: f32;
    var phi_1613_: f32;
    var phi_1614_: f32;
    var phi_1627_: f32;
    var phi_1628_: f32;
    var phi_1270_: f32;
    var phi_1273_: f32;
    var local_2: f32;
    var local_3: f32;
    var local_4: f32;
    var local_5: f32;
    var local_6: f32;
    var local_7: f32;
    var local_8: f32;
    var local_9: f32;
    var phi_1641_: f32;
    var local_10: f32;
    var phi_1659_: vec4<f32>;
    var phi_1668_: vec2<f32>;
    var phi_1684_: vec4<f32>;
    var phi_1685_: bool;
    var phi_1703_: f32;
    var phi_1714_: f32;
    var phi_1725_: f32;
    var phi_1743_: f32;
    var phi_1754_: f32;
    var phi_1765_: f32;
    var phi_1768_: vec4<f32>;
    var phi_1798_: f32;
    var phi_1801_: u32;
    var phi_1813_: vec2<f32>;
    var phi_1827_: bool;
    var phi_1852_: f32;
    var phi_1855_: f32;
    var phi_1857_: u32;
    var phi_1892_: f32;
    var phi_1906_: f32;
    var phi_1930_: f32;
    var phi_1944_: f32;
    var phi_1970_: f32;
    var phi_1984_: f32;
    var phi_2008_: f32;
    var phi_2022_: f32;
    var phi_2048_: f32;
    var phi_2062_: f32;
    var phi_2086_: f32;
    var phi_2100_: f32;
    var phi_2167_: f32;
    var phi_2168_: f32;
    var phi_2169_: f32;
    var phi_2196_: f32;
    var phi_2197_: f32;
    var phi_2210_: f32;
    var phi_2211_: f32;
    var phi_1853_: f32;
    var phi_1856_: f32;
    var phi_2221_: f32;
    var phi_2224_: f32;
    var phi_2226_: u32;
    var phi_2261_: f32;
    var phi_2275_: f32;
    var phi_2299_: f32;
    var phi_2313_: f32;
    var phi_2339_: f32;
    var phi_2353_: f32;
    var phi_2377_: f32;
    var phi_2391_: f32;
    var phi_2417_: f32;
    var phi_2431_: f32;
    var phi_2455_: f32;
    var phi_2469_: f32;
    var phi_2536_: f32;
    var phi_2537_: f32;
    var phi_2538_: f32;
    var phi_2565_: f32;
    var phi_2566_: f32;
    var phi_2579_: f32;
    var phi_2580_: f32;
    var phi_2222_: f32;
    var phi_2225_: f32;
    var local_11: f32;
    var local_12: f32;
    var local_13: f32;
    var local_14: f32;
    var local_15: f32;
    var local_16: f32;
    var local_17: f32;
    var local_18: f32;
    var phi_2593_: f32;
    var local_19: f32;
    var phi_2608_: f32;
    var phi_2627_: vec4<f32>;
    var phi_2653_: f32;
    var phi_2661_: vec4<f32>;
    var phi_2669_: bool;
    var phi_2687_: f32;
    var phi_2698_: f32;
    var phi_2709_: f32;
    var phi_2713_: vec4<f32>;
    var phi_2714_: vec4<f32>;
    var local_20: f32;
    var local_21: f32;
    var local_22: u32;
    var local_23: f32;
    var local_24: f32;
    var local_25: f32;
    var local_26: f32;
    var local_27: f32;
    var local_28: f32;
    var local_29: f32;
    var local_30: f32;
    var local_31: f32;
    var local_32: f32;

    let _e106 = invarTEXCOORD0_1;
    let _e107 = invarTEXCOORD1_1;
    let _e108 = invarTEXCOORD2_1;
    let _e109 = invarTEXCOORD3_1;
    let _e110 = invarTEXCOORD4_1;
    let _e111 = invarTEXCOORD5_1;
    let _e112 = invarTEXCOORD7_1;
    switch bitcast<i32>(0u) {
        default: {
            let _e115 = invarTEXCOORD6_1[0i];
            let _e117 = invarTEXCOORD6_1[1i];
            let _e119 = invarTEXCOORD6_1[3i];
            let _e120 = bitcast<f32>(_e119);
            let _e124 = invarTEXCOORD6_1[2i];
            let _e125 = _e108.zw;
            let _e126 = _e108.xy;
            let _e129 = (max((_e125 - _e126), vec2<f32>(0f, 0f)) * 0.5f);
            let _e132 = (_e106 - ((_e126 + _e125) * 0.5f));
            phi_184_ = false;
            if ((_e117 & 4u) != 0u) {
                phi_184_ = (_e120 != 0f);
            }
            let _e135 = phi_184_;
            if _e135 {
                let _e142 = vec4(abs(_e120));
                switch bitcast<i32>(0u) {
                    default: {
                        if (_e132.x > 0f) {
                            phi_205_ = _e142.zy;
                        } else {
                            phi_205_ = _e142.wx;
                        }
                        let _e150 = phi_205_;
                        if (_e132.y > 0f) {
                            phi_213_ = _e150.x;
                        } else {
                            phi_213_ = _e150.y;
                        }
                        let _e156 = phi_213_;
                        let _e161 = max(min(_e156, min(_e129.x, _e129.y)), 0f);
                        let _e165 = ((abs(_e132) - _e129) + vec2(_e161));
                        phi_226_ = false;
                        if (_e120 < 0f) {
                            phi_226_ = (_e161 > 0f);
                        }
                        let _e168 = phi_226_;
                        if _e168 {
                            let _e169 = max(_e165, vec2<f32>(0f, 0f));
                            let _e170 = (_e169 * _e169);
                            let _e172 = sqrt(length(_e170));
                            if (_e172 > 0.0001f) {
                                phi_242_ = (length((_e170 * _e169)) / ((_e172 * _e172) * _e172));
                            } else {
                                phi_242_ = 1f;
                            }
                            let _e180 = phi_242_;
                            phi_259_ = (((min(max(_e165.x, _e165.y), 0f) + _e172) - _e161) / max(_e180, 0.0001f));
                            break;
                        }
                        phi_259_ = ((min(max(_e165.x, _e165.y), 0f) + length(max(_e165, vec2<f32>(0f, 0f)))) - _e161);
                        break;
                    }
                }
                let _e198 = phi_259_;
                phi_260_ = _e198;
            } else {
                let _e137 = (abs(_e132) - _e129);
                phi_260_ = max(_e137.x, _e137.y);
            }
            let _e200 = phi_260_;
            phi_264_ = 1f;
            phi_267_ = clamp((0.5f - _e200), 0f, 1f);
            phi_269_ = _e124;
            loop {
                let _e204 = phi_264_;
                let _e206 = phi_267_;
                let _e208 = phi_269_;
                local = _e206;
                local_1 = _e204;
                if (_e208 != 0u) {
                    let _e213 = g_clip_shapes.member[_e208].bounds;
                    let _e217 = g_clip_shapes.member[_e208].radii;
                    let _e221 = g_clip_shapes.member[_e208].meta_;
                    let _e225 = g_clip_shapes.member[_e208].mask_params;
                    let _e229 = ((_e221.y >> bitcast<u32>(1u)) & 7u);
                    let _e231 = ((_e221.y & 16u) != 0u);
                    if (_e229 == 0u) {
                        let _e442 = (_e213.zw * 0.5f);
                        let _e445 = ((_e106 - _e213.xy) - _e442);
                        switch bitcast<i32>(0u) {
                            default: {
                                if (_e445.x > 0f) {
                                    phi_535_ = _e217.zy;
                                } else {
                                    phi_535_ = _e217.wx;
                                }
                                let _e454 = phi_535_;
                                if (_e445.y > 0f) {
                                    phi_543_ = _e454.x;
                                } else {
                                    phi_543_ = _e454.y;
                                }
                                let _e460 = phi_543_;
                                let _e465 = max(min(_e460, min(_e442.x, _e442.y)), 0f);
                                let _e469 = ((abs(_e445) - _e442) + vec2(_e465));
                                phi_556_ = false;
                                if ((_e221.y & 1u) != 0u) {
                                    phi_556_ = (_e465 > 0f);
                                }
                                let _e472 = phi_556_;
                                if _e472 {
                                    let _e473 = max(_e469, vec2<f32>(0f, 0f));
                                    let _e474 = (_e473 * _e473);
                                    let _e476 = sqrt(length(_e474));
                                    if (_e476 > 0.0001f) {
                                        phi_572_ = (length((_e474 * _e473)) / ((_e476 * _e476) * _e476));
                                    } else {
                                        phi_572_ = 1f;
                                    }
                                    let _e484 = phi_572_;
                                    phi_589_ = (((min(max(_e469.x, _e469.y), 0f) + _e476) - _e465) / max(_e484, 0.0001f));
                                    break;
                                }
                                phi_589_ = ((min(max(_e469.x, _e469.y), 0f) + length(max(_e469, vec2<f32>(0f, 0f)))) - _e465);
                                break;
                            }
                        }
                        let _e502 = phi_589_;
                        let _e504 = clamp((0.5f - _e502), 0f, 1f);
                        phi_595_ = _e504;
                        if _e231 {
                            phi_595_ = (1f - _e504);
                        }
                        let _e507 = phi_595_;
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e514 = ((_e221.z & 32768u) << bitcast<u32>(16u));
                                let _e517 = (((_e221.z & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e518 = (_e221.z & 1023u);
                                if (_e517 == 0u) {
                                    if (_e518 == 0u) {
                                        phi_634_ = bitcast<f32>(_e514);
                                        break;
                                    }
                                    let _e522 = f32(_e518);
                                    if (_e514 != 0u) {
                                        phi_620_ = (_e522 * -0.000000059604645f);
                                    } else {
                                        phi_620_ = (_e522 * 0.000000059604645f);
                                    }
                                    let _e527 = phi_620_;
                                    phi_634_ = _e527;
                                    break;
                                }
                                if (_e517 == 31u) {
                                    phi_634_ = bitcast<f32>(((_e514 | 2139095040u) | (_e518 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_634_ = bitcast<f32>(((_e514 | ((_e517 + 112u) << bitcast<u32>(23u))) | (_e518 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e543 = phi_634_;
                        let _e545 = (_e221.z >> bitcast<u32>(16u));
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e550 = ((_e545 & 32768u) << bitcast<u32>(16u));
                                let _e553 = (((_e545 & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e554 = (_e545 & 1023u);
                                if (_e553 == 0u) {
                                    if (_e554 == 0u) {
                                        phi_672_ = bitcast<f32>(_e550);
                                        break;
                                    }
                                    let _e558 = f32(_e554);
                                    if (_e550 != 0u) {
                                        phi_658_ = (_e558 * -0.000000059604645f);
                                    } else {
                                        phi_658_ = (_e558 * 0.000000059604645f);
                                    }
                                    let _e563 = phi_658_;
                                    phi_672_ = _e563;
                                    break;
                                }
                                if (_e553 == 31u) {
                                    phi_672_ = bitcast<f32>(((_e550 | 2139095040u) | (_e554 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_672_ = bitcast<f32>(((_e550 | ((_e553 + 112u) << bitcast<u32>(23u))) | (_e554 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e579 = phi_672_;
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e585 = ((_e221.w & 32768u) << bitcast<u32>(16u));
                                let _e588 = (((_e221.w & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e589 = (_e221.w & 1023u);
                                if (_e588 == 0u) {
                                    if (_e589 == 0u) {
                                        phi_710_ = bitcast<f32>(_e585);
                                        break;
                                    }
                                    let _e593 = f32(_e589);
                                    if (_e585 != 0u) {
                                        phi_696_ = (_e593 * -0.000000059604645f);
                                    } else {
                                        phi_696_ = (_e593 * 0.000000059604645f);
                                    }
                                    let _e598 = phi_696_;
                                    phi_710_ = _e598;
                                    break;
                                }
                                if (_e588 == 31u) {
                                    phi_710_ = bitcast<f32>(((_e585 | 2139095040u) | (_e589 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_710_ = bitcast<f32>(((_e585 | ((_e588 + 112u) << bitcast<u32>(23u))) | (_e589 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e614 = phi_710_;
                        let _e616 = (_e221.w >> bitcast<u32>(16u));
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e621 = ((_e616 & 32768u) << bitcast<u32>(16u));
                                let _e624 = (((_e616 & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e625 = (_e616 & 1023u);
                                if (_e624 == 0u) {
                                    if (_e625 == 0u) {
                                        phi_748_ = bitcast<f32>(_e621);
                                        break;
                                    }
                                    let _e629 = f32(_e625);
                                    if (_e621 != 0u) {
                                        phi_734_ = (_e629 * -0.000000059604645f);
                                    } else {
                                        phi_734_ = (_e629 * 0.000000059604645f);
                                    }
                                    let _e634 = phi_734_;
                                    phi_748_ = _e634;
                                    break;
                                }
                                if (_e624 == 31u) {
                                    phi_748_ = bitcast<f32>(((_e621 | 2139095040u) | (_e625 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_748_ = bitcast<f32>(((_e621 | ((_e624 + 112u) << bitcast<u32>(23u))) | (_e625 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e650 = phi_748_;
                        phi_758_ = _e204;
                        if (_e543 > 0f) {
                            let _e653 = invarTEXCOORD0_1[1i];
                            phi_758_ = (_e204 * smoothstep(0f, _e543, (_e653 - _e213.y)));
                        }
                        let _e659 = phi_758_;
                        phi_770_ = _e659;
                        if (_e579 > 0f) {
                            let _e665 = invarTEXCOORD0_1[1i];
                            phi_770_ = (_e659 * smoothstep(0f, _e579, ((_e213.y + _e213.w) - _e665)));
                        }
                        let _e670 = phi_770_;
                        phi_780_ = _e670;
                        if (_e614 > 0f) {
                            let _e673 = invarTEXCOORD0_1[0i];
                            phi_780_ = (_e670 * smoothstep(0f, _e614, (_e673 - _e213.x)));
                        }
                        let _e679 = phi_780_;
                        phi_792_ = _e679;
                        if (_e650 > 0f) {
                            let _e685 = invarTEXCOORD0_1[0i];
                            phi_792_ = (_e679 * smoothstep(0f, _e650, ((_e213.x + _e213.z) - _e685)));
                        }
                        let _e690 = phi_792_;
                        phi_265_ = _e690;
                        phi_268_ = min(_e206, _e507);
                    } else {
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e238 = ((_e221.z & 32768u) << bitcast<u32>(16u));
                                let _e241 = (((_e221.z & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e242 = (_e221.z & 1023u);
                                if (_e241 == 0u) {
                                    if (_e242 == 0u) {
                                        phi_328_ = bitcast<f32>(_e238);
                                        break;
                                    }
                                    let _e246 = f32(_e242);
                                    if (_e238 != 0u) {
                                        phi_314_ = (_e246 * -0.000000059604645f);
                                    } else {
                                        phi_314_ = (_e246 * 0.000000059604645f);
                                    }
                                    let _e251 = phi_314_;
                                    phi_328_ = _e251;
                                    break;
                                }
                                if (_e241 == 31u) {
                                    phi_328_ = bitcast<f32>(((_e238 | 2139095040u) | (_e242 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_328_ = bitcast<f32>(((_e238 | ((_e241 + 112u) << bitcast<u32>(23u))) | (_e242 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e267 = phi_328_;
                        let _e269 = (_e221.z >> bitcast<u32>(16u));
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e274 = ((_e269 & 32768u) << bitcast<u32>(16u));
                                let _e277 = (((_e269 & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e278 = (_e269 & 1023u);
                                if (_e277 == 0u) {
                                    if (_e278 == 0u) {
                                        phi_366_ = bitcast<f32>(_e274);
                                        break;
                                    }
                                    let _e282 = f32(_e278);
                                    if (_e274 != 0u) {
                                        phi_352_ = (_e282 * -0.000000059604645f);
                                    } else {
                                        phi_352_ = (_e282 * 0.000000059604645f);
                                    }
                                    let _e287 = phi_352_;
                                    phi_366_ = _e287;
                                    break;
                                }
                                if (_e277 == 31u) {
                                    phi_366_ = bitcast<f32>(((_e274 | 2139095040u) | (_e278 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_366_ = bitcast<f32>(((_e274 | ((_e277 + 112u) << bitcast<u32>(23u))) | (_e278 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e303 = phi_366_;
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e309 = ((_e221.w & 32768u) << bitcast<u32>(16u));
                                let _e312 = (((_e221.w & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e313 = (_e221.w & 1023u);
                                if (_e312 == 0u) {
                                    if (_e313 == 0u) {
                                        phi_404_ = bitcast<f32>(_e309);
                                        break;
                                    }
                                    let _e317 = f32(_e313);
                                    if (_e309 != 0u) {
                                        phi_390_ = (_e317 * -0.000000059604645f);
                                    } else {
                                        phi_390_ = (_e317 * 0.000000059604645f);
                                    }
                                    let _e322 = phi_390_;
                                    phi_404_ = _e322;
                                    break;
                                }
                                if (_e312 == 31u) {
                                    phi_404_ = bitcast<f32>(((_e309 | 2139095040u) | (_e313 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_404_ = bitcast<f32>(((_e309 | ((_e312 + 112u) << bitcast<u32>(23u))) | (_e313 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e338 = phi_404_;
                        let _e340 = (_e221.w >> bitcast<u32>(16u));
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e345 = ((_e340 & 32768u) << bitcast<u32>(16u));
                                let _e348 = (((_e340 & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e349 = (_e340 & 1023u);
                                if (_e348 == 0u) {
                                    if (_e349 == 0u) {
                                        phi_442_ = bitcast<f32>(_e345);
                                        break;
                                    }
                                    let _e353 = f32(_e349);
                                    if (_e345 != 0u) {
                                        phi_428_ = (_e353 * -0.000000059604645f);
                                    } else {
                                        phi_428_ = (_e353 * 0.000000059604645f);
                                    }
                                    let _e358 = phi_428_;
                                    phi_442_ = _e358;
                                    break;
                                }
                                if (_e348 == 31u) {
                                    phi_442_ = bitcast<f32>(((_e345 | 2139095040u) | (_e349 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_442_ = bitcast<f32>(((_e345 | ((_e348 + 112u) << bitcast<u32>(23u))) | (_e349 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e374 = phi_442_;
                        if (_e229 == 1u) {
                            let _e417 = clamp(((dot(_e106, _e225.xy) - _e225.z) * _e225.w), 0f, 1f);
                            switch bitcast<i32>(0u) {
                                default: {
                                    let _e419 = (_e374 - _e338);
                                    if (abs(_e419) > 0.00001f) {
                                        let _e424 = clamp(((_e417 - _e338) / _e419), 0f, 1f);
                                        phi_510_ = ((_e424 * _e424) * (3f - (2f * _e424)));
                                        break;
                                    }
                                    phi_510_ = select(0f, 1f, (_e417 >= _e338));
                                    break;
                                }
                            }
                            let _e432 = phi_510_;
                            phi_511_ = _e432;
                        } else {
                            if (_e229 == 2u) {
                                let _e393 = length(((_e106 - _e225.xy) * _e225.zw));
                                switch bitcast<i32>(0u) {
                                    default: {
                                        let _e395 = (_e374 - _e338);
                                        if (abs(_e395) > 0.00001f) {
                                            let _e400 = clamp(((_e393 - _e338) / _e395), 0f, 1f);
                                            phi_485_ = ((_e400 * _e400) * (3f - (2f * _e400)));
                                            break;
                                        }
                                        phi_485_ = select(0f, 1f, (_e393 >= _e338));
                                        break;
                                    }
                                }
                                let _e408 = phi_485_;
                                phi_486_ = _e408;
                            } else {
                                let _e386 = textureSampleLevel(g_mask_tex, g_mask_smp, mix(_e225.xy, _e225.zw, clamp(((_e106 - _e213.xy) / max(_e213.zw, vec2<f32>(0.0001f, 0.0001f))), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f))), 0f);
                                phi_486_ = (1f - _e386.w);
                            }
                            let _e410 = phi_486_;
                            phi_511_ = _e410;
                        }
                        let _e434 = phi_511_;
                        phi_515_ = _e434;
                        if _e231 {
                            phi_515_ = (1f - _e434);
                        }
                        let _e437 = phi_515_;
                        phi_265_ = (_e204 * clamp(mix(_e267, _e303, _e437), 0f, 1f));
                        phi_268_ = _e206;
                    }
                    let _e692 = phi_265_;
                    let _e694 = phi_268_;
                    local_20 = _e692;
                    local_21 = _e694;
                    local_22 = _e221.x;
                    continue;
                } else {
                    break;
                }
                continuing {
                    let _e2572 = local_20;
                    phi_264_ = _e2572;
                    let _e2575 = local_21;
                    phi_267_ = _e2575;
                    let _e2578 = local_22;
                    phi_269_ = _e2578;
                }
            }
            let _e697 = local;
            let _e699 = local_1;
            let _e700 = (_e697 * _e699);
            let _e702 = max(_e107.zw, vec2<f32>(0.0001f, 0.0001f));
            let _e703 = (_e702 * 0.5f);
            let _e705 = (_e107.xy + _e703);
            let _e706 = (_e106 - _e705);
            let _e707 = (_e115 == 4u);
            phi_805_ = false;
            if _e707 {
                phi_805_ = ((_e117 & 32u) != 0u);
            }
            let _e711 = phi_805_;
            phi_821_ = _e700;
            if _e711 {
                let _e714 = (_e705.x + dot(_e112, _e706));
                let _e716 = invarTEXCOORD5_1[0i];
                let _e719 = invarTEXCOORD5_1[1i];
                phi_821_ = (_e700 * clamp((0.5f + min((_e714 - _e716), (_e719 - _e714))), 0f, 1f));
            }
            let _e726 = phi_821_;
            if (_e726 <= 0f) {
                phi_2714_ = vec4<f32>(0f, 0f, 0f, 0f);
                break;
            }
            kRgss = array<vec2<f32>, 4>(vec2<f32>(-0.125f, -0.375f), vec2<f32>(0.375f, -0.125f), vec2<f32>(0.125f, 0.375f), vec2<f32>(-0.375f, 0.125f));
            let _e731 = (min(_e702.x, _e702.y) < 42f);
            let _e732 = select(1u, 4u, _e731);
            let _e733 = (vec2<f32>(1f, 1f) / _e702);
            if _e731 {
                phi_835_ = (_e702 * 2f);
            } else {
                phi_835_ = _e702;
            }
            let _e736 = phi_835_;
            if _e707 {
                let _e1644 = invarTEXCOORD7_1[0i];
                let _e1648 = invarTEXCOORD7_1[1i];
                let _e1651 = ((_e1644 * _e706.x) + (_e1648 * _e706.y));
                let _e1655 = ((-(_e1648) * _e706.x) + (_e1644 * _e706.y));
                let _e1663 = vec2<f32>(((_e1651 + _e703.x) / _e702.x), (1f - ((_e1655 + _e703.y) / _e702.y)));
                phi_1798_ = 0f;
                phi_1801_ = 0u;
                loop {
                    let _e1665 = phi_1798_;
                    let _e1667 = phi_1801_;
                    local_19 = _e1665;
                    if (_e1667 < _e732) {
                        if _e731 {
                            let _e1670 = kRgss[_e1667];
                            phi_1813_ = (_e1663 + (_e1670 * _e733));
                        } else {
                            phi_1813_ = _e1663;
                        }
                        let _e1674 = phi_1813_;
                        let _e1676 = invarTEXCOORD8_1[0i];
                        let _e1678 = invarTEXCOORD8_1[1i];
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e1680 = (_e1678 & 65535u);
                                let _e1683 = ((_e1678 >> bitcast<u32>(16u)) & 65535u);
                                phi_1827_ = true;
                                if (_e1680 != 0u) {
                                    phi_1827_ = (_e1683 == 0u);
                                }
                                let _e1687 = phi_1827_;
                                if _e1687 {
                                    phi_2593_ = 0f;
                                    break;
                                }
                                let _e1707 = g_slug_bands.member[((_e1676 + bitcast<u32>(clamp(i32((_e1674.y * f32(_e1680))), 0i, (bitcast<i32>(_e1680) - 1i)))) * 2u)];
                                phi_1852_ = 0f;
                                phi_1855_ = 0f;
                                phi_1857_ = 0u;
                                loop {
                                    let _e1711 = phi_1852_;
                                    let _e1713 = phi_1855_;
                                    let _e1715 = phi_1857_;
                                    local_11 = _e1713;
                                    local_12 = _e1711;
                                    local_15 = _e1711;
                                    local_17 = _e1713;
                                    if (_e1715 < _e1707.x) {
                                        let _e1723 = g_slug_bands.member[(((_e1676 + _e1707.y) + _e1715) * 2u)][0i];
                                        let _e1726 = g_slug_curves.member[_e1723];
                                        switch bitcast<i32>(0u) {
                                            default: {
                                                let _e1732 = ((_e1726.x & 32768u) << bitcast<u32>(16u));
                                                let _e1735 = (((_e1726.x & 65535u) >> bitcast<u32>(10u)) & 31u);
                                                let _e1736 = (_e1726.x & 1023u);
                                                if (_e1735 == 0u) {
                                                    if (_e1736 == 0u) {
                                                        phi_1906_ = bitcast<f32>(_e1732);
                                                        break;
                                                    }
                                                    let _e1740 = f32(_e1736);
                                                    if (_e1732 != 0u) {
                                                        phi_1892_ = (_e1740 * -0.000000059604645f);
                                                    } else {
                                                        phi_1892_ = (_e1740 * 0.000000059604645f);
                                                    }
                                                    let _e1745 = phi_1892_;
                                                    phi_1906_ = _e1745;
                                                    break;
                                                }
                                                if (_e1735 == 31u) {
                                                    phi_1906_ = bitcast<f32>(((_e1732 | 2139095040u) | (_e1736 << bitcast<u32>(13u))));
                                                    break;
                                                }
                                                phi_1906_ = bitcast<f32>(((_e1732 | ((_e1735 + 112u) << bitcast<u32>(23u))) | (_e1736 << bitcast<u32>(13u))));
                                                break;
                                            }
                                        }
                                        let _e1761 = phi_1906_;
                                        let _e1763 = (_e1726.x >> bitcast<u32>(16u));
                                        switch bitcast<i32>(0u) {
                                            default: {
                                                let _e1768 = ((_e1763 & 32768u) << bitcast<u32>(16u));
                                                let _e1771 = (((_e1763 & 65535u) >> bitcast<u32>(10u)) & 31u);
                                                let _e1772 = (_e1763 & 1023u);
                                                if (_e1771 == 0u) {
                                                    if (_e1772 == 0u) {
                                                        phi_1944_ = bitcast<f32>(_e1768);
                                                        break;
                                                    }
                                                    let _e1776 = f32(_e1772);
                                                    if (_e1768 != 0u) {
                                                        phi_1930_ = (_e1776 * -0.000000059604645f);
                                                    } else {
                                                        phi_1930_ = (_e1776 * 0.000000059604645f);
                                                    }
                                                    let _e1781 = phi_1930_;
                                                    phi_1944_ = _e1781;
                                                    break;
                                                }
                                                if (_e1771 == 31u) {
                                                    phi_1944_ = bitcast<f32>(((_e1768 | 2139095040u) | (_e1772 << bitcast<u32>(13u))));
                                                    break;
                                                }
                                                phi_1944_ = bitcast<f32>(((_e1768 | ((_e1771 + 112u) << bitcast<u32>(23u))) | (_e1772 << bitcast<u32>(13u))));
                                                break;
                                            }
                                        }
                                        let _e1797 = phi_1944_;
                                        let _e1799 = (vec2<f32>(_e1761, _e1797) - _e1674);
                                        switch bitcast<i32>(0u) {
                                            default: {
                                                let _e1805 = ((_e1726.y & 32768u) << bitcast<u32>(16u));
                                                let _e1808 = (((_e1726.y & 65535u) >> bitcast<u32>(10u)) & 31u);
                                                let _e1809 = (_e1726.y & 1023u);
                                                if (_e1808 == 0u) {
                                                    if (_e1809 == 0u) {
                                                        phi_1984_ = bitcast<f32>(_e1805);
                                                        break;
                                                    }
                                                    let _e1813 = f32(_e1809);
                                                    if (_e1805 != 0u) {
                                                        phi_1970_ = (_e1813 * -0.000000059604645f);
                                                    } else {
                                                        phi_1970_ = (_e1813 * 0.000000059604645f);
                                                    }
                                                    let _e1818 = phi_1970_;
                                                    phi_1984_ = _e1818;
                                                    break;
                                                }
                                                if (_e1808 == 31u) {
                                                    phi_1984_ = bitcast<f32>(((_e1805 | 2139095040u) | (_e1809 << bitcast<u32>(13u))));
                                                    break;
                                                }
                                                phi_1984_ = bitcast<f32>(((_e1805 | ((_e1808 + 112u) << bitcast<u32>(23u))) | (_e1809 << bitcast<u32>(13u))));
                                                break;
                                            }
                                        }
                                        let _e1834 = phi_1984_;
                                        let _e1836 = (_e1726.y >> bitcast<u32>(16u));
                                        switch bitcast<i32>(0u) {
                                            default: {
                                                let _e1841 = ((_e1836 & 32768u) << bitcast<u32>(16u));
                                                let _e1844 = (((_e1836 & 65535u) >> bitcast<u32>(10u)) & 31u);
                                                let _e1845 = (_e1836 & 1023u);
                                                if (_e1844 == 0u) {
                                                    if (_e1845 == 0u) {
                                                        phi_2022_ = bitcast<f32>(_e1841);
                                                        break;
                                                    }
                                                    let _e1849 = f32(_e1845);
                                                    if (_e1841 != 0u) {
                                                        phi_2008_ = (_e1849 * -0.000000059604645f);
                                                    } else {
                                                        phi_2008_ = (_e1849 * 0.000000059604645f);
                                                    }
                                                    let _e1854 = phi_2008_;
                                                    phi_2022_ = _e1854;
                                                    break;
                                                }
                                                if (_e1844 == 31u) {
                                                    phi_2022_ = bitcast<f32>(((_e1841 | 2139095040u) | (_e1845 << bitcast<u32>(13u))));
                                                    break;
                                                }
                                                phi_2022_ = bitcast<f32>(((_e1841 | ((_e1844 + 112u) << bitcast<u32>(23u))) | (_e1845 << bitcast<u32>(13u))));
                                                break;
                                            }
                                        }
                                        let _e1870 = phi_2022_;
                                        let _e1872 = (vec2<f32>(_e1834, _e1870) - _e1674);
                                        switch bitcast<i32>(0u) {
                                            default: {
                                                let _e1878 = ((_e1726.z & 32768u) << bitcast<u32>(16u));
                                                let _e1881 = (((_e1726.z & 65535u) >> bitcast<u32>(10u)) & 31u);
                                                let _e1882 = (_e1726.z & 1023u);
                                                if (_e1881 == 0u) {
                                                    if (_e1882 == 0u) {
                                                        phi_2062_ = bitcast<f32>(_e1878);
                                                        break;
                                                    }
                                                    let _e1886 = f32(_e1882);
                                                    if (_e1878 != 0u) {
                                                        phi_2048_ = (_e1886 * -0.000000059604645f);
                                                    } else {
                                                        phi_2048_ = (_e1886 * 0.000000059604645f);
                                                    }
                                                    let _e1891 = phi_2048_;
                                                    phi_2062_ = _e1891;
                                                    break;
                                                }
                                                if (_e1881 == 31u) {
                                                    phi_2062_ = bitcast<f32>(((_e1878 | 2139095040u) | (_e1882 << bitcast<u32>(13u))));
                                                    break;
                                                }
                                                phi_2062_ = bitcast<f32>(((_e1878 | ((_e1881 + 112u) << bitcast<u32>(23u))) | (_e1882 << bitcast<u32>(13u))));
                                                break;
                                            }
                                        }
                                        let _e1907 = phi_2062_;
                                        let _e1909 = (_e1726.z >> bitcast<u32>(16u));
                                        switch bitcast<i32>(0u) {
                                            default: {
                                                let _e1914 = ((_e1909 & 32768u) << bitcast<u32>(16u));
                                                let _e1917 = (((_e1909 & 65535u) >> bitcast<u32>(10u)) & 31u);
                                                let _e1918 = (_e1909 & 1023u);
                                                if (_e1917 == 0u) {
                                                    if (_e1918 == 0u) {
                                                        phi_2100_ = bitcast<f32>(_e1914);
                                                        break;
                                                    }
                                                    let _e1922 = f32(_e1918);
                                                    if (_e1914 != 0u) {
                                                        phi_2086_ = (_e1922 * -0.000000059604645f);
                                                    } else {
                                                        phi_2086_ = (_e1922 * 0.000000059604645f);
                                                    }
                                                    let _e1927 = phi_2086_;
                                                    phi_2100_ = _e1927;
                                                    break;
                                                }
                                                if (_e1917 == 31u) {
                                                    phi_2100_ = bitcast<f32>(((_e1914 | 2139095040u) | (_e1918 << bitcast<u32>(13u))));
                                                    break;
                                                }
                                                phi_2100_ = bitcast<f32>(((_e1914 | ((_e1917 + 112u) << bitcast<u32>(23u))) | (_e1918 << bitcast<u32>(13u))));
                                                break;
                                            }
                                        }
                                        let _e1943 = phi_2100_;
                                        let _e1945 = (vec2<f32>(_e1907, _e1943) - _e1674);
                                        if ((max(max(_e1799.x, _e1872.x), _e1945.x) * _e736.x) < -0.5f) {
                                            break;
                                        }
                                        let _e1974 = (11892u >> bitcast<u32>(((((bitcast<u32>(_e1945.y) >> bitcast<u32>(29u)) & 4u) | ((((bitcast<u32>(_e1872.y) >> bitcast<u32>(30u)) & 2u) | ((bitcast<u32>(_e1799.y) >> bitcast<u32>(31u)) & 4294967293u)) & 4294967291u)) & 31u)));
                                        let _e1975 = (_e1974 & 257u);
                                        phi_1853_ = _e1711;
                                        phi_1856_ = _e1713;
                                        if (_e1975 != 0u) {
                                            let _e1977 = vec4<f32>(_e1799.x, _e1799.y, _e1872.x, _e1872.y);
                                            let _e1978 = _e1977.xy;
                                            let _e1979 = _e1977.zw;
                                            let _e1982 = ((_e1978 - (_e1979 * 2f)) + _e1945);
                                            let _e1983 = (_e1978 - _e1979);
                                            if (abs(_e1982.y) < 0.000015258789f) {
                                                if (abs(_e1983.y) > 0.000001f) {
                                                    phi_2167_ = clamp((_e1799.y * (0.5f / _e1983.y)), -10000f, 10000f);
                                                } else {
                                                    phi_2167_ = 0.5f;
                                                }
                                                let _e2005 = phi_2167_;
                                                phi_2168_ = _e2005;
                                                phi_2169_ = _e2005;
                                            } else {
                                                let _e1987 = (1f / _e1982.y);
                                                let _e1993 = sqrt(max(((_e1983.y * _e1983.y) - (_e1982.y * _e1799.y)), 0f));
                                                phi_2168_ = ((_e1983.y + _e1993) * _e1987);
                                                phi_2169_ = ((_e1983.y - _e1993) * _e1987);
                                            }
                                            let _e2007 = phi_2168_;
                                            let _e2009 = phi_2169_;
                                            let _e2013 = (_e1983.x * 2f);
                                            let _e2022 = (vec2<f32>(((((_e1982.x * _e2009) - _e2013) * _e2009) + _e1799.x), ((((_e1982.x * _e2007) - _e2013) * _e2007) + _e1799.x)) * _e736.x);
                                            phi_2196_ = _e1711;
                                            phi_2197_ = _e1713;
                                            if ((_e1974 & 1u) != 0u) {
                                                phi_2196_ = max(_e1711, clamp((1f - (abs(_e2022.x) * 2f)), 0f, 1f));
                                                phi_2197_ = (_e1713 + clamp((_e2022.x + 0.5f), 0f, 1f));
                                            }
                                            let _e2035 = phi_2196_;
                                            let _e2037 = phi_2197_;
                                            phi_2210_ = _e2035;
                                            phi_2211_ = _e2037;
                                            if (_e1975 > 1u) {
                                                phi_2210_ = max(_e2035, clamp((1f - (abs(_e2022.y) * 2f)), 0f, 1f));
                                                phi_2211_ = (_e2037 - clamp((_e2022.y + 0.5f), 0f, 1f));
                                            }
                                            let _e2049 = phi_2210_;
                                            let _e2051 = phi_2211_;
                                            phi_1853_ = _e2049;
                                            phi_1856_ = _e2051;
                                        }
                                        let _e2053 = phi_1853_;
                                        let _e2055 = phi_1856_;
                                        local_29 = _e2053;
                                        local_30 = _e2055;
                                        continue;
                                    } else {
                                        break;
                                    }
                                    continuing {
                                        let _e2708 = local_29;
                                        phi_1852_ = _e2708;
                                        let _e2711 = local_30;
                                        phi_1855_ = _e2711;
                                        phi_1857_ = (_e1715 + 1u);
                                    }
                                }
                                let _e2063 = g_slug_bands.member[(((_e1676 + _e1680) + bitcast<u32>(clamp(i32((_e1674.x * f32(_e1683))), 0i, (bitcast<i32>(_e1683) - 1i)))) * 2u)];
                                phi_2221_ = 0f;
                                phi_2224_ = 0f;
                                phi_2226_ = 0u;
                                loop {
                                    let _e2067 = phi_2221_;
                                    let _e2069 = phi_2224_;
                                    let _e2071 = phi_2226_;
                                    local_13 = _e2069;
                                    local_14 = _e2067;
                                    local_16 = _e2067;
                                    local_18 = _e2069;
                                    if (_e2071 < _e2063.x) {
                                        let _e2079 = g_slug_bands.member[(((_e1676 + _e2063.y) + _e2071) * 2u)][0i];
                                        let _e2082 = g_slug_curves.member[_e2079];
                                        switch bitcast<i32>(0u) {
                                            default: {
                                                let _e2088 = ((_e2082.x & 32768u) << bitcast<u32>(16u));
                                                let _e2091 = (((_e2082.x & 65535u) >> bitcast<u32>(10u)) & 31u);
                                                let _e2092 = (_e2082.x & 1023u);
                                                if (_e2091 == 0u) {
                                                    if (_e2092 == 0u) {
                                                        phi_2275_ = bitcast<f32>(_e2088);
                                                        break;
                                                    }
                                                    let _e2096 = f32(_e2092);
                                                    if (_e2088 != 0u) {
                                                        phi_2261_ = (_e2096 * -0.000000059604645f);
                                                    } else {
                                                        phi_2261_ = (_e2096 * 0.000000059604645f);
                                                    }
                                                    let _e2101 = phi_2261_;
                                                    phi_2275_ = _e2101;
                                                    break;
                                                }
                                                if (_e2091 == 31u) {
                                                    phi_2275_ = bitcast<f32>(((_e2088 | 2139095040u) | (_e2092 << bitcast<u32>(13u))));
                                                    break;
                                                }
                                                phi_2275_ = bitcast<f32>(((_e2088 | ((_e2091 + 112u) << bitcast<u32>(23u))) | (_e2092 << bitcast<u32>(13u))));
                                                break;
                                            }
                                        }
                                        let _e2117 = phi_2275_;
                                        let _e2119 = (_e2082.x >> bitcast<u32>(16u));
                                        switch bitcast<i32>(0u) {
                                            default: {
                                                let _e2124 = ((_e2119 & 32768u) << bitcast<u32>(16u));
                                                let _e2127 = (((_e2119 & 65535u) >> bitcast<u32>(10u)) & 31u);
                                                let _e2128 = (_e2119 & 1023u);
                                                if (_e2127 == 0u) {
                                                    if (_e2128 == 0u) {
                                                        phi_2313_ = bitcast<f32>(_e2124);
                                                        break;
                                                    }
                                                    let _e2132 = f32(_e2128);
                                                    if (_e2124 != 0u) {
                                                        phi_2299_ = (_e2132 * -0.000000059604645f);
                                                    } else {
                                                        phi_2299_ = (_e2132 * 0.000000059604645f);
                                                    }
                                                    let _e2137 = phi_2299_;
                                                    phi_2313_ = _e2137;
                                                    break;
                                                }
                                                if (_e2127 == 31u) {
                                                    phi_2313_ = bitcast<f32>(((_e2124 | 2139095040u) | (_e2128 << bitcast<u32>(13u))));
                                                    break;
                                                }
                                                phi_2313_ = bitcast<f32>(((_e2124 | ((_e2127 + 112u) << bitcast<u32>(23u))) | (_e2128 << bitcast<u32>(13u))));
                                                break;
                                            }
                                        }
                                        let _e2153 = phi_2313_;
                                        let _e2155 = (vec2<f32>(_e2117, _e2153) - _e1674);
                                        switch bitcast<i32>(0u) {
                                            default: {
                                                let _e2161 = ((_e2082.y & 32768u) << bitcast<u32>(16u));
                                                let _e2164 = (((_e2082.y & 65535u) >> bitcast<u32>(10u)) & 31u);
                                                let _e2165 = (_e2082.y & 1023u);
                                                if (_e2164 == 0u) {
                                                    if (_e2165 == 0u) {
                                                        phi_2353_ = bitcast<f32>(_e2161);
                                                        break;
                                                    }
                                                    let _e2169 = f32(_e2165);
                                                    if (_e2161 != 0u) {
                                                        phi_2339_ = (_e2169 * -0.000000059604645f);
                                                    } else {
                                                        phi_2339_ = (_e2169 * 0.000000059604645f);
                                                    }
                                                    let _e2174 = phi_2339_;
                                                    phi_2353_ = _e2174;
                                                    break;
                                                }
                                                if (_e2164 == 31u) {
                                                    phi_2353_ = bitcast<f32>(((_e2161 | 2139095040u) | (_e2165 << bitcast<u32>(13u))));
                                                    break;
                                                }
                                                phi_2353_ = bitcast<f32>(((_e2161 | ((_e2164 + 112u) << bitcast<u32>(23u))) | (_e2165 << bitcast<u32>(13u))));
                                                break;
                                            }
                                        }
                                        let _e2190 = phi_2353_;
                                        let _e2192 = (_e2082.y >> bitcast<u32>(16u));
                                        switch bitcast<i32>(0u) {
                                            default: {
                                                let _e2197 = ((_e2192 & 32768u) << bitcast<u32>(16u));
                                                let _e2200 = (((_e2192 & 65535u) >> bitcast<u32>(10u)) & 31u);
                                                let _e2201 = (_e2192 & 1023u);
                                                if (_e2200 == 0u) {
                                                    if (_e2201 == 0u) {
                                                        phi_2391_ = bitcast<f32>(_e2197);
                                                        break;
                                                    }
                                                    let _e2205 = f32(_e2201);
                                                    if (_e2197 != 0u) {
                                                        phi_2377_ = (_e2205 * -0.000000059604645f);
                                                    } else {
                                                        phi_2377_ = (_e2205 * 0.000000059604645f);
                                                    }
                                                    let _e2210 = phi_2377_;
                                                    phi_2391_ = _e2210;
                                                    break;
                                                }
                                                if (_e2200 == 31u) {
                                                    phi_2391_ = bitcast<f32>(((_e2197 | 2139095040u) | (_e2201 << bitcast<u32>(13u))));
                                                    break;
                                                }
                                                phi_2391_ = bitcast<f32>(((_e2197 | ((_e2200 + 112u) << bitcast<u32>(23u))) | (_e2201 << bitcast<u32>(13u))));
                                                break;
                                            }
                                        }
                                        let _e2226 = phi_2391_;
                                        let _e2228 = (vec2<f32>(_e2190, _e2226) - _e1674);
                                        switch bitcast<i32>(0u) {
                                            default: {
                                                let _e2234 = ((_e2082.z & 32768u) << bitcast<u32>(16u));
                                                let _e2237 = (((_e2082.z & 65535u) >> bitcast<u32>(10u)) & 31u);
                                                let _e2238 = (_e2082.z & 1023u);
                                                if (_e2237 == 0u) {
                                                    if (_e2238 == 0u) {
                                                        phi_2431_ = bitcast<f32>(_e2234);
                                                        break;
                                                    }
                                                    let _e2242 = f32(_e2238);
                                                    if (_e2234 != 0u) {
                                                        phi_2417_ = (_e2242 * -0.000000059604645f);
                                                    } else {
                                                        phi_2417_ = (_e2242 * 0.000000059604645f);
                                                    }
                                                    let _e2247 = phi_2417_;
                                                    phi_2431_ = _e2247;
                                                    break;
                                                }
                                                if (_e2237 == 31u) {
                                                    phi_2431_ = bitcast<f32>(((_e2234 | 2139095040u) | (_e2238 << bitcast<u32>(13u))));
                                                    break;
                                                }
                                                phi_2431_ = bitcast<f32>(((_e2234 | ((_e2237 + 112u) << bitcast<u32>(23u))) | (_e2238 << bitcast<u32>(13u))));
                                                break;
                                            }
                                        }
                                        let _e2263 = phi_2431_;
                                        let _e2265 = (_e2082.z >> bitcast<u32>(16u));
                                        switch bitcast<i32>(0u) {
                                            default: {
                                                let _e2270 = ((_e2265 & 32768u) << bitcast<u32>(16u));
                                                let _e2273 = (((_e2265 & 65535u) >> bitcast<u32>(10u)) & 31u);
                                                let _e2274 = (_e2265 & 1023u);
                                                if (_e2273 == 0u) {
                                                    if (_e2274 == 0u) {
                                                        phi_2469_ = bitcast<f32>(_e2270);
                                                        break;
                                                    }
                                                    let _e2278 = f32(_e2274);
                                                    if (_e2270 != 0u) {
                                                        phi_2455_ = (_e2278 * -0.000000059604645f);
                                                    } else {
                                                        phi_2455_ = (_e2278 * 0.000000059604645f);
                                                    }
                                                    let _e2283 = phi_2455_;
                                                    phi_2469_ = _e2283;
                                                    break;
                                                }
                                                if (_e2273 == 31u) {
                                                    phi_2469_ = bitcast<f32>(((_e2270 | 2139095040u) | (_e2274 << bitcast<u32>(13u))));
                                                    break;
                                                }
                                                phi_2469_ = bitcast<f32>(((_e2270 | ((_e2273 + 112u) << bitcast<u32>(23u))) | (_e2274 << bitcast<u32>(13u))));
                                                break;
                                            }
                                        }
                                        let _e2299 = phi_2469_;
                                        let _e2301 = (vec2<f32>(_e2263, _e2299) - _e1674);
                                        if ((max(max(_e2155.y, _e2228.y), _e2301.y) * _e736.y) < -0.5f) {
                                            break;
                                        }
                                        let _e2330 = (11892u >> bitcast<u32>(((((bitcast<u32>(_e2301.x) >> bitcast<u32>(29u)) & 4u) | ((((bitcast<u32>(_e2228.x) >> bitcast<u32>(30u)) & 2u) | ((bitcast<u32>(_e2155.x) >> bitcast<u32>(31u)) & 4294967293u)) & 4294967291u)) & 31u)));
                                        let _e2331 = (_e2330 & 257u);
                                        phi_2222_ = _e2067;
                                        phi_2225_ = _e2069;
                                        if (_e2331 != 0u) {
                                            let _e2333 = vec4<f32>(_e2155.x, _e2155.y, _e2228.x, _e2228.y);
                                            let _e2334 = _e2333.xy;
                                            let _e2335 = _e2333.zw;
                                            let _e2338 = ((_e2334 - (_e2335 * 2f)) + _e2301);
                                            let _e2339 = (_e2334 - _e2335);
                                            if (abs(_e2338.x) < 0.000015258789f) {
                                                if (abs(_e2339.x) > 0.000001f) {
                                                    phi_2536_ = clamp((_e2155.x * (0.5f / _e2339.x)), -10000f, 10000f);
                                                } else {
                                                    phi_2536_ = 0.5f;
                                                }
                                                let _e2361 = phi_2536_;
                                                phi_2537_ = _e2361;
                                                phi_2538_ = _e2361;
                                            } else {
                                                let _e2343 = (1f / _e2338.x);
                                                let _e2349 = sqrt(max(((_e2339.x * _e2339.x) - (_e2338.x * _e2155.x)), 0f));
                                                phi_2537_ = ((_e2339.x + _e2349) * _e2343);
                                                phi_2538_ = ((_e2339.x - _e2349) * _e2343);
                                            }
                                            let _e2363 = phi_2537_;
                                            let _e2365 = phi_2538_;
                                            let _e2369 = (_e2339.y * 2f);
                                            let _e2378 = (vec2<f32>(((((_e2338.y * _e2365) - _e2369) * _e2365) + _e2155.y), ((((_e2338.y * _e2363) - _e2369) * _e2363) + _e2155.y)) * _e736.y);
                                            phi_2565_ = _e2067;
                                            phi_2566_ = _e2069;
                                            if ((_e2330 & 1u) != 0u) {
                                                phi_2565_ = max(_e2067, clamp((1f - (abs(_e2378.x) * 2f)), 0f, 1f));
                                                phi_2566_ = (_e2069 - clamp((_e2378.x + 0.5f), 0f, 1f));
                                            }
                                            let _e2391 = phi_2565_;
                                            let _e2393 = phi_2566_;
                                            phi_2579_ = _e2391;
                                            phi_2580_ = _e2393;
                                            if (_e2331 > 1u) {
                                                phi_2579_ = max(_e2391, clamp((1f - (abs(_e2378.y) * 2f)), 0f, 1f));
                                                phi_2580_ = (_e2393 + clamp((_e2378.y + 0.5f), 0f, 1f));
                                            }
                                            let _e2405 = phi_2579_;
                                            let _e2407 = phi_2580_;
                                            phi_2222_ = _e2405;
                                            phi_2225_ = _e2407;
                                        }
                                        let _e2409 = phi_2222_;
                                        let _e2411 = phi_2225_;
                                        local_31 = _e2409;
                                        local_32 = _e2411;
                                        continue;
                                    } else {
                                        break;
                                    }
                                    continuing {
                                        let _e2736 = local_31;
                                        phi_2221_ = _e2736;
                                        let _e2739 = local_32;
                                        phi_2224_ = _e2739;
                                        phi_2226_ = (_e2071 + 1u);
                                    }
                                }
                                let _e2414 = local_11;
                                let _e2416 = local_12;
                                let _e2419 = local_13;
                                let _e2421 = local_14;
                                let _e2426 = local_15;
                                let _e2428 = local_16;
                                let _e2433 = local_17;
                                let _e2436 = local_18;
                                phi_2593_ = clamp(max((abs(((_e2414 * _e2416) + (_e2419 * _e2421))) / max((_e2426 + _e2428), 0.000015258789f)), min(abs(_e2433), abs(_e2436))), 0f, 1f);
                                break;
                            }
                        }
                        let _e2442 = phi_2593_;
                        local_28 = (_e1665 + _e2442);
                        continue;
                    } else {
                        break;
                    }
                    continuing {
                        let _e2702 = local_28;
                        phi_1798_ = _e2702;
                        phi_1801_ = (_e1667 + 1u);
                    }
                }
                let _e2447 = local_19;
                let _e2448 = (_e2447 * select(1f, 0.25f, _e731));
                phi_2608_ = _e2448;
                if any((_e112 != vec2<f32>(1f, 0f))) {
                    phi_2608_ = (_e2448 * clamp((0.5f - max((abs(_e1651) - _e703.x), (abs(_e1655) - _e703.y))), 0f, 1f));
                }
                let _e2460 = phi_2608_;
                phi_2627_ = _e109;
                if ((_e117 & 33u) == 1u) {
                    let _e2464 = invarTEXCOORD0_1[0i];
                    let _e2466 = invarTEXCOORD1_1[0i];
                    let _e2469 = invarTEXCOORD5_1[0i];
                    let _e2471 = invarTEXCOORD5_1[1i];
                    phi_2627_ = mix(_e109, _e110, vec4(smoothstep(_e2469, max(_e2471, (_e2469 + 0.5f)), (_e2464 - _e2466))));
                }
                let _e2478 = phi_2627_;
                phi_2653_ = _e2460;
                if ((_e117 & 16u) != 0u) {
                    let _e2483 = clamp(((28f - _e702.y) * 0.0625f), 0f, 1f);
                    let _e2488 = (2f * pow(clamp(dot(_e2478.xyz, vec3<f32>(0.2126f, 0.7152f, 0.0722f)), 0f, 1f), 0.45454544f));
                    let _e2499 = mix(_e2460, (_e2460 * (2f - _e2460)), ((clamp((1f - _e2488), 0f, 1f) * 0.24f) * _e2483));
                    phi_2653_ = mix(_e2499, (_e2499 * _e2499), ((clamp((_e2488 - 1f), 0f, 1f) * 0.14f) * _e2483));
                }
                let _e2503 = phi_2653_;
                phi_2661_ = (vec4<f32>(_e2478.x, _e2478.y, _e2478.z, 1f) * (_e2478.w * _e2503));
            } else {
                let _e738 = ((_e706 + _e703) / _e702);
                let _e742 = vec2<f32>(_e738.x, (1f - _e738.y));
                phi_846_ = 0f;
                phi_849_ = 0u;
                loop {
                    let _e744 = phi_846_;
                    let _e746 = phi_849_;
                    local_10 = _e744;
                    if (_e746 < _e732) {
                        if _e731 {
                            let _e749 = kRgss[_e746];
                            phi_861_ = (_e742 + (_e749 * _e733));
                        } else {
                            phi_861_ = _e742;
                        }
                        let _e753 = phi_861_;
                        let _e755 = invarTEXCOORD8_1[0i];
                        let _e757 = invarTEXCOORD8_1[1i];
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e759 = (_e757 & 65535u);
                                let _e762 = ((_e757 >> bitcast<u32>(16u)) & 65535u);
                                phi_875_ = true;
                                if (_e759 != 0u) {
                                    phi_875_ = (_e762 == 0u);
                                }
                                let _e766 = phi_875_;
                                if _e766 {
                                    phi_1641_ = 0f;
                                    break;
                                }
                                let _e786 = g_slug_bands.member[((_e755 + bitcast<u32>(clamp(i32((_e753.y * f32(_e759))), 0i, (bitcast<i32>(_e759) - 1i)))) * 2u)];
                                phi_900_ = 0f;
                                phi_903_ = 0f;
                                phi_905_ = 0u;
                                loop {
                                    let _e790 = phi_900_;
                                    let _e792 = phi_903_;
                                    let _e794 = phi_905_;
                                    local_2 = _e792;
                                    local_3 = _e790;
                                    local_6 = _e790;
                                    local_8 = _e792;
                                    if (_e794 < _e786.x) {
                                        let _e802 = g_slug_bands.member[(((_e755 + _e786.y) + _e794) * 2u)][0i];
                                        let _e805 = g_slug_curves.member[_e802];
                                        switch bitcast<i32>(0u) {
                                            default: {
                                                let _e811 = ((_e805.x & 32768u) << bitcast<u32>(16u));
                                                let _e814 = (((_e805.x & 65535u) >> bitcast<u32>(10u)) & 31u);
                                                let _e815 = (_e805.x & 1023u);
                                                if (_e814 == 0u) {
                                                    if (_e815 == 0u) {
                                                        phi_954_ = bitcast<f32>(_e811);
                                                        break;
                                                    }
                                                    let _e819 = f32(_e815);
                                                    if (_e811 != 0u) {
                                                        phi_940_ = (_e819 * -0.000000059604645f);
                                                    } else {
                                                        phi_940_ = (_e819 * 0.000000059604645f);
                                                    }
                                                    let _e824 = phi_940_;
                                                    phi_954_ = _e824;
                                                    break;
                                                }
                                                if (_e814 == 31u) {
                                                    phi_954_ = bitcast<f32>(((_e811 | 2139095040u) | (_e815 << bitcast<u32>(13u))));
                                                    break;
                                                }
                                                phi_954_ = bitcast<f32>(((_e811 | ((_e814 + 112u) << bitcast<u32>(23u))) | (_e815 << bitcast<u32>(13u))));
                                                break;
                                            }
                                        }
                                        let _e840 = phi_954_;
                                        let _e842 = (_e805.x >> bitcast<u32>(16u));
                                        switch bitcast<i32>(0u) {
                                            default: {
                                                let _e847 = ((_e842 & 32768u) << bitcast<u32>(16u));
                                                let _e850 = (((_e842 & 65535u) >> bitcast<u32>(10u)) & 31u);
                                                let _e851 = (_e842 & 1023u);
                                                if (_e850 == 0u) {
                                                    if (_e851 == 0u) {
                                                        phi_992_ = bitcast<f32>(_e847);
                                                        break;
                                                    }
                                                    let _e855 = f32(_e851);
                                                    if (_e847 != 0u) {
                                                        phi_978_ = (_e855 * -0.000000059604645f);
                                                    } else {
                                                        phi_978_ = (_e855 * 0.000000059604645f);
                                                    }
                                                    let _e860 = phi_978_;
                                                    phi_992_ = _e860;
                                                    break;
                                                }
                                                if (_e850 == 31u) {
                                                    phi_992_ = bitcast<f32>(((_e847 | 2139095040u) | (_e851 << bitcast<u32>(13u))));
                                                    break;
                                                }
                                                phi_992_ = bitcast<f32>(((_e847 | ((_e850 + 112u) << bitcast<u32>(23u))) | (_e851 << bitcast<u32>(13u))));
                                                break;
                                            }
                                        }
                                        let _e876 = phi_992_;
                                        let _e878 = (vec2<f32>(_e840, _e876) - _e753);
                                        switch bitcast<i32>(0u) {
                                            default: {
                                                let _e884 = ((_e805.y & 32768u) << bitcast<u32>(16u));
                                                let _e887 = (((_e805.y & 65535u) >> bitcast<u32>(10u)) & 31u);
                                                let _e888 = (_e805.y & 1023u);
                                                if (_e887 == 0u) {
                                                    if (_e888 == 0u) {
                                                        phi_1032_ = bitcast<f32>(_e884);
                                                        break;
                                                    }
                                                    let _e892 = f32(_e888);
                                                    if (_e884 != 0u) {
                                                        phi_1018_ = (_e892 * -0.000000059604645f);
                                                    } else {
                                                        phi_1018_ = (_e892 * 0.000000059604645f);
                                                    }
                                                    let _e897 = phi_1018_;
                                                    phi_1032_ = _e897;
                                                    break;
                                                }
                                                if (_e887 == 31u) {
                                                    phi_1032_ = bitcast<f32>(((_e884 | 2139095040u) | (_e888 << bitcast<u32>(13u))));
                                                    break;
                                                }
                                                phi_1032_ = bitcast<f32>(((_e884 | ((_e887 + 112u) << bitcast<u32>(23u))) | (_e888 << bitcast<u32>(13u))));
                                                break;
                                            }
                                        }
                                        let _e913 = phi_1032_;
                                        let _e915 = (_e805.y >> bitcast<u32>(16u));
                                        switch bitcast<i32>(0u) {
                                            default: {
                                                let _e920 = ((_e915 & 32768u) << bitcast<u32>(16u));
                                                let _e923 = (((_e915 & 65535u) >> bitcast<u32>(10u)) & 31u);
                                                let _e924 = (_e915 & 1023u);
                                                if (_e923 == 0u) {
                                                    if (_e924 == 0u) {
                                                        phi_1070_ = bitcast<f32>(_e920);
                                                        break;
                                                    }
                                                    let _e928 = f32(_e924);
                                                    if (_e920 != 0u) {
                                                        phi_1056_ = (_e928 * -0.000000059604645f);
                                                    } else {
                                                        phi_1056_ = (_e928 * 0.000000059604645f);
                                                    }
                                                    let _e933 = phi_1056_;
                                                    phi_1070_ = _e933;
                                                    break;
                                                }
                                                if (_e923 == 31u) {
                                                    phi_1070_ = bitcast<f32>(((_e920 | 2139095040u) | (_e924 << bitcast<u32>(13u))));
                                                    break;
                                                }
                                                phi_1070_ = bitcast<f32>(((_e920 | ((_e923 + 112u) << bitcast<u32>(23u))) | (_e924 << bitcast<u32>(13u))));
                                                break;
                                            }
                                        }
                                        let _e949 = phi_1070_;
                                        let _e951 = (vec2<f32>(_e913, _e949) - _e753);
                                        switch bitcast<i32>(0u) {
                                            default: {
                                                let _e957 = ((_e805.z & 32768u) << bitcast<u32>(16u));
                                                let _e960 = (((_e805.z & 65535u) >> bitcast<u32>(10u)) & 31u);
                                                let _e961 = (_e805.z & 1023u);
                                                if (_e960 == 0u) {
                                                    if (_e961 == 0u) {
                                                        phi_1110_ = bitcast<f32>(_e957);
                                                        break;
                                                    }
                                                    let _e965 = f32(_e961);
                                                    if (_e957 != 0u) {
                                                        phi_1096_ = (_e965 * -0.000000059604645f);
                                                    } else {
                                                        phi_1096_ = (_e965 * 0.000000059604645f);
                                                    }
                                                    let _e970 = phi_1096_;
                                                    phi_1110_ = _e970;
                                                    break;
                                                }
                                                if (_e960 == 31u) {
                                                    phi_1110_ = bitcast<f32>(((_e957 | 2139095040u) | (_e961 << bitcast<u32>(13u))));
                                                    break;
                                                }
                                                phi_1110_ = bitcast<f32>(((_e957 | ((_e960 + 112u) << bitcast<u32>(23u))) | (_e961 << bitcast<u32>(13u))));
                                                break;
                                            }
                                        }
                                        let _e986 = phi_1110_;
                                        let _e988 = (_e805.z >> bitcast<u32>(16u));
                                        switch bitcast<i32>(0u) {
                                            default: {
                                                let _e993 = ((_e988 & 32768u) << bitcast<u32>(16u));
                                                let _e996 = (((_e988 & 65535u) >> bitcast<u32>(10u)) & 31u);
                                                let _e997 = (_e988 & 1023u);
                                                if (_e996 == 0u) {
                                                    if (_e997 == 0u) {
                                                        phi_1148_ = bitcast<f32>(_e993);
                                                        break;
                                                    }
                                                    let _e1001 = f32(_e997);
                                                    if (_e993 != 0u) {
                                                        phi_1134_ = (_e1001 * -0.000000059604645f);
                                                    } else {
                                                        phi_1134_ = (_e1001 * 0.000000059604645f);
                                                    }
                                                    let _e1006 = phi_1134_;
                                                    phi_1148_ = _e1006;
                                                    break;
                                                }
                                                if (_e996 == 31u) {
                                                    phi_1148_ = bitcast<f32>(((_e993 | 2139095040u) | (_e997 << bitcast<u32>(13u))));
                                                    break;
                                                }
                                                phi_1148_ = bitcast<f32>(((_e993 | ((_e996 + 112u) << bitcast<u32>(23u))) | (_e997 << bitcast<u32>(13u))));
                                                break;
                                            }
                                        }
                                        let _e1022 = phi_1148_;
                                        let _e1024 = (vec2<f32>(_e986, _e1022) - _e753);
                                        if ((max(max(_e878.x, _e951.x), _e1024.x) * _e736.x) < -0.5f) {
                                            break;
                                        }
                                        let _e1053 = (11892u >> bitcast<u32>(((((bitcast<u32>(_e1024.y) >> bitcast<u32>(29u)) & 4u) | ((((bitcast<u32>(_e951.y) >> bitcast<u32>(30u)) & 2u) | ((bitcast<u32>(_e878.y) >> bitcast<u32>(31u)) & 4294967293u)) & 4294967291u)) & 31u)));
                                        let _e1054 = (_e1053 & 257u);
                                        phi_901_ = _e790;
                                        phi_904_ = _e792;
                                        if (_e1054 != 0u) {
                                            let _e1056 = vec4<f32>(_e878.x, _e878.y, _e951.x, _e951.y);
                                            let _e1057 = _e1056.xy;
                                            let _e1058 = _e1056.zw;
                                            let _e1061 = ((_e1057 - (_e1058 * 2f)) + _e1024);
                                            let _e1062 = (_e1057 - _e1058);
                                            if (abs(_e1061.y) < 0.000015258789f) {
                                                if (abs(_e1062.y) > 0.000001f) {
                                                    phi_1215_ = clamp((_e878.y * (0.5f / _e1062.y)), -10000f, 10000f);
                                                } else {
                                                    phi_1215_ = 0.5f;
                                                }
                                                let _e1084 = phi_1215_;
                                                phi_1216_ = _e1084;
                                                phi_1217_ = _e1084;
                                            } else {
                                                let _e1066 = (1f / _e1061.y);
                                                let _e1072 = sqrt(max(((_e1062.y * _e1062.y) - (_e1061.y * _e878.y)), 0f));
                                                phi_1216_ = ((_e1062.y + _e1072) * _e1066);
                                                phi_1217_ = ((_e1062.y - _e1072) * _e1066);
                                            }
                                            let _e1086 = phi_1216_;
                                            let _e1088 = phi_1217_;
                                            let _e1092 = (_e1062.x * 2f);
                                            let _e1101 = (vec2<f32>(((((_e1061.x * _e1088) - _e1092) * _e1088) + _e878.x), ((((_e1061.x * _e1086) - _e1092) * _e1086) + _e878.x)) * _e736.x);
                                            phi_1244_ = _e790;
                                            phi_1245_ = _e792;
                                            if ((_e1053 & 1u) != 0u) {
                                                phi_1244_ = max(_e790, clamp((1f - (abs(_e1101.x) * 2f)), 0f, 1f));
                                                phi_1245_ = (_e792 + clamp((_e1101.x + 0.5f), 0f, 1f));
                                            }
                                            let _e1114 = phi_1244_;
                                            let _e1116 = phi_1245_;
                                            phi_1258_ = _e1114;
                                            phi_1259_ = _e1116;
                                            if (_e1054 > 1u) {
                                                phi_1258_ = max(_e1114, clamp((1f - (abs(_e1101.y) * 2f)), 0f, 1f));
                                                phi_1259_ = (_e1116 - clamp((_e1101.y + 0.5f), 0f, 1f));
                                            }
                                            let _e1128 = phi_1258_;
                                            let _e1130 = phi_1259_;
                                            phi_901_ = _e1128;
                                            phi_904_ = _e1130;
                                        }
                                        let _e1132 = phi_901_;
                                        let _e1134 = phi_904_;
                                        local_24 = _e1132;
                                        local_25 = _e1134;
                                        continue;
                                    } else {
                                        break;
                                    }
                                    continuing {
                                        let _e2625 = local_24;
                                        phi_900_ = _e2625;
                                        let _e2628 = local_25;
                                        phi_903_ = _e2628;
                                        phi_905_ = (_e794 + 1u);
                                    }
                                }
                                let _e1142 = g_slug_bands.member[(((_e755 + _e759) + bitcast<u32>(clamp(i32((_e753.x * f32(_e762))), 0i, (bitcast<i32>(_e762) - 1i)))) * 2u)];
                                phi_1269_ = 0f;
                                phi_1272_ = 0f;
                                phi_1274_ = 0u;
                                loop {
                                    let _e1146 = phi_1269_;
                                    let _e1148 = phi_1272_;
                                    let _e1150 = phi_1274_;
                                    local_4 = _e1148;
                                    local_5 = _e1146;
                                    local_7 = _e1146;
                                    local_9 = _e1148;
                                    if (_e1150 < _e1142.x) {
                                        let _e1158 = g_slug_bands.member[(((_e755 + _e1142.y) + _e1150) * 2u)][0i];
                                        let _e1161 = g_slug_curves.member[_e1158];
                                        switch bitcast<i32>(0u) {
                                            default: {
                                                let _e1167 = ((_e1161.x & 32768u) << bitcast<u32>(16u));
                                                let _e1170 = (((_e1161.x & 65535u) >> bitcast<u32>(10u)) & 31u);
                                                let _e1171 = (_e1161.x & 1023u);
                                                if (_e1170 == 0u) {
                                                    if (_e1171 == 0u) {
                                                        phi_1323_ = bitcast<f32>(_e1167);
                                                        break;
                                                    }
                                                    let _e1175 = f32(_e1171);
                                                    if (_e1167 != 0u) {
                                                        phi_1309_ = (_e1175 * -0.000000059604645f);
                                                    } else {
                                                        phi_1309_ = (_e1175 * 0.000000059604645f);
                                                    }
                                                    let _e1180 = phi_1309_;
                                                    phi_1323_ = _e1180;
                                                    break;
                                                }
                                                if (_e1170 == 31u) {
                                                    phi_1323_ = bitcast<f32>(((_e1167 | 2139095040u) | (_e1171 << bitcast<u32>(13u))));
                                                    break;
                                                }
                                                phi_1323_ = bitcast<f32>(((_e1167 | ((_e1170 + 112u) << bitcast<u32>(23u))) | (_e1171 << bitcast<u32>(13u))));
                                                break;
                                            }
                                        }
                                        let _e1196 = phi_1323_;
                                        let _e1198 = (_e1161.x >> bitcast<u32>(16u));
                                        switch bitcast<i32>(0u) {
                                            default: {
                                                let _e1203 = ((_e1198 & 32768u) << bitcast<u32>(16u));
                                                let _e1206 = (((_e1198 & 65535u) >> bitcast<u32>(10u)) & 31u);
                                                let _e1207 = (_e1198 & 1023u);
                                                if (_e1206 == 0u) {
                                                    if (_e1207 == 0u) {
                                                        phi_1361_ = bitcast<f32>(_e1203);
                                                        break;
                                                    }
                                                    let _e1211 = f32(_e1207);
                                                    if (_e1203 != 0u) {
                                                        phi_1347_ = (_e1211 * -0.000000059604645f);
                                                    } else {
                                                        phi_1347_ = (_e1211 * 0.000000059604645f);
                                                    }
                                                    let _e1216 = phi_1347_;
                                                    phi_1361_ = _e1216;
                                                    break;
                                                }
                                                if (_e1206 == 31u) {
                                                    phi_1361_ = bitcast<f32>(((_e1203 | 2139095040u) | (_e1207 << bitcast<u32>(13u))));
                                                    break;
                                                }
                                                phi_1361_ = bitcast<f32>(((_e1203 | ((_e1206 + 112u) << bitcast<u32>(23u))) | (_e1207 << bitcast<u32>(13u))));
                                                break;
                                            }
                                        }
                                        let _e1232 = phi_1361_;
                                        let _e1234 = (vec2<f32>(_e1196, _e1232) - _e753);
                                        switch bitcast<i32>(0u) {
                                            default: {
                                                let _e1240 = ((_e1161.y & 32768u) << bitcast<u32>(16u));
                                                let _e1243 = (((_e1161.y & 65535u) >> bitcast<u32>(10u)) & 31u);
                                                let _e1244 = (_e1161.y & 1023u);
                                                if (_e1243 == 0u) {
                                                    if (_e1244 == 0u) {
                                                        phi_1401_ = bitcast<f32>(_e1240);
                                                        break;
                                                    }
                                                    let _e1248 = f32(_e1244);
                                                    if (_e1240 != 0u) {
                                                        phi_1387_ = (_e1248 * -0.000000059604645f);
                                                    } else {
                                                        phi_1387_ = (_e1248 * 0.000000059604645f);
                                                    }
                                                    let _e1253 = phi_1387_;
                                                    phi_1401_ = _e1253;
                                                    break;
                                                }
                                                if (_e1243 == 31u) {
                                                    phi_1401_ = bitcast<f32>(((_e1240 | 2139095040u) | (_e1244 << bitcast<u32>(13u))));
                                                    break;
                                                }
                                                phi_1401_ = bitcast<f32>(((_e1240 | ((_e1243 + 112u) << bitcast<u32>(23u))) | (_e1244 << bitcast<u32>(13u))));
                                                break;
                                            }
                                        }
                                        let _e1269 = phi_1401_;
                                        let _e1271 = (_e1161.y >> bitcast<u32>(16u));
                                        switch bitcast<i32>(0u) {
                                            default: {
                                                let _e1276 = ((_e1271 & 32768u) << bitcast<u32>(16u));
                                                let _e1279 = (((_e1271 & 65535u) >> bitcast<u32>(10u)) & 31u);
                                                let _e1280 = (_e1271 & 1023u);
                                                if (_e1279 == 0u) {
                                                    if (_e1280 == 0u) {
                                                        phi_1439_ = bitcast<f32>(_e1276);
                                                        break;
                                                    }
                                                    let _e1284 = f32(_e1280);
                                                    if (_e1276 != 0u) {
                                                        phi_1425_ = (_e1284 * -0.000000059604645f);
                                                    } else {
                                                        phi_1425_ = (_e1284 * 0.000000059604645f);
                                                    }
                                                    let _e1289 = phi_1425_;
                                                    phi_1439_ = _e1289;
                                                    break;
                                                }
                                                if (_e1279 == 31u) {
                                                    phi_1439_ = bitcast<f32>(((_e1276 | 2139095040u) | (_e1280 << bitcast<u32>(13u))));
                                                    break;
                                                }
                                                phi_1439_ = bitcast<f32>(((_e1276 | ((_e1279 + 112u) << bitcast<u32>(23u))) | (_e1280 << bitcast<u32>(13u))));
                                                break;
                                            }
                                        }
                                        let _e1305 = phi_1439_;
                                        let _e1307 = (vec2<f32>(_e1269, _e1305) - _e753);
                                        switch bitcast<i32>(0u) {
                                            default: {
                                                let _e1313 = ((_e1161.z & 32768u) << bitcast<u32>(16u));
                                                let _e1316 = (((_e1161.z & 65535u) >> bitcast<u32>(10u)) & 31u);
                                                let _e1317 = (_e1161.z & 1023u);
                                                if (_e1316 == 0u) {
                                                    if (_e1317 == 0u) {
                                                        phi_1479_ = bitcast<f32>(_e1313);
                                                        break;
                                                    }
                                                    let _e1321 = f32(_e1317);
                                                    if (_e1313 != 0u) {
                                                        phi_1465_ = (_e1321 * -0.000000059604645f);
                                                    } else {
                                                        phi_1465_ = (_e1321 * 0.000000059604645f);
                                                    }
                                                    let _e1326 = phi_1465_;
                                                    phi_1479_ = _e1326;
                                                    break;
                                                }
                                                if (_e1316 == 31u) {
                                                    phi_1479_ = bitcast<f32>(((_e1313 | 2139095040u) | (_e1317 << bitcast<u32>(13u))));
                                                    break;
                                                }
                                                phi_1479_ = bitcast<f32>(((_e1313 | ((_e1316 + 112u) << bitcast<u32>(23u))) | (_e1317 << bitcast<u32>(13u))));
                                                break;
                                            }
                                        }
                                        let _e1342 = phi_1479_;
                                        let _e1344 = (_e1161.z >> bitcast<u32>(16u));
                                        switch bitcast<i32>(0u) {
                                            default: {
                                                let _e1349 = ((_e1344 & 32768u) << bitcast<u32>(16u));
                                                let _e1352 = (((_e1344 & 65535u) >> bitcast<u32>(10u)) & 31u);
                                                let _e1353 = (_e1344 & 1023u);
                                                if (_e1352 == 0u) {
                                                    if (_e1353 == 0u) {
                                                        phi_1517_ = bitcast<f32>(_e1349);
                                                        break;
                                                    }
                                                    let _e1357 = f32(_e1353);
                                                    if (_e1349 != 0u) {
                                                        phi_1503_ = (_e1357 * -0.000000059604645f);
                                                    } else {
                                                        phi_1503_ = (_e1357 * 0.000000059604645f);
                                                    }
                                                    let _e1362 = phi_1503_;
                                                    phi_1517_ = _e1362;
                                                    break;
                                                }
                                                if (_e1352 == 31u) {
                                                    phi_1517_ = bitcast<f32>(((_e1349 | 2139095040u) | (_e1353 << bitcast<u32>(13u))));
                                                    break;
                                                }
                                                phi_1517_ = bitcast<f32>(((_e1349 | ((_e1352 + 112u) << bitcast<u32>(23u))) | (_e1353 << bitcast<u32>(13u))));
                                                break;
                                            }
                                        }
                                        let _e1378 = phi_1517_;
                                        let _e1380 = (vec2<f32>(_e1342, _e1378) - _e753);
                                        if ((max(max(_e1234.y, _e1307.y), _e1380.y) * _e736.y) < -0.5f) {
                                            break;
                                        }
                                        let _e1409 = (11892u >> bitcast<u32>(((((bitcast<u32>(_e1380.x) >> bitcast<u32>(29u)) & 4u) | ((((bitcast<u32>(_e1307.x) >> bitcast<u32>(30u)) & 2u) | ((bitcast<u32>(_e1234.x) >> bitcast<u32>(31u)) & 4294967293u)) & 4294967291u)) & 31u)));
                                        let _e1410 = (_e1409 & 257u);
                                        phi_1270_ = _e1146;
                                        phi_1273_ = _e1148;
                                        if (_e1410 != 0u) {
                                            let _e1412 = vec4<f32>(_e1234.x, _e1234.y, _e1307.x, _e1307.y);
                                            let _e1413 = _e1412.xy;
                                            let _e1414 = _e1412.zw;
                                            let _e1417 = ((_e1413 - (_e1414 * 2f)) + _e1380);
                                            let _e1418 = (_e1413 - _e1414);
                                            if (abs(_e1417.x) < 0.000015258789f) {
                                                if (abs(_e1418.x) > 0.000001f) {
                                                    phi_1584_ = clamp((_e1234.x * (0.5f / _e1418.x)), -10000f, 10000f);
                                                } else {
                                                    phi_1584_ = 0.5f;
                                                }
                                                let _e1440 = phi_1584_;
                                                phi_1585_ = _e1440;
                                                phi_1586_ = _e1440;
                                            } else {
                                                let _e1422 = (1f / _e1417.x);
                                                let _e1428 = sqrt(max(((_e1418.x * _e1418.x) - (_e1417.x * _e1234.x)), 0f));
                                                phi_1585_ = ((_e1418.x + _e1428) * _e1422);
                                                phi_1586_ = ((_e1418.x - _e1428) * _e1422);
                                            }
                                            let _e1442 = phi_1585_;
                                            let _e1444 = phi_1586_;
                                            let _e1448 = (_e1418.y * 2f);
                                            let _e1457 = (vec2<f32>(((((_e1417.y * _e1444) - _e1448) * _e1444) + _e1234.y), ((((_e1417.y * _e1442) - _e1448) * _e1442) + _e1234.y)) * _e736.y);
                                            phi_1613_ = _e1146;
                                            phi_1614_ = _e1148;
                                            if ((_e1409 & 1u) != 0u) {
                                                phi_1613_ = max(_e1146, clamp((1f - (abs(_e1457.x) * 2f)), 0f, 1f));
                                                phi_1614_ = (_e1148 - clamp((_e1457.x + 0.5f), 0f, 1f));
                                            }
                                            let _e1470 = phi_1613_;
                                            let _e1472 = phi_1614_;
                                            phi_1627_ = _e1470;
                                            phi_1628_ = _e1472;
                                            if (_e1410 > 1u) {
                                                phi_1627_ = max(_e1470, clamp((1f - (abs(_e1457.y) * 2f)), 0f, 1f));
                                                phi_1628_ = (_e1472 + clamp((_e1457.y + 0.5f), 0f, 1f));
                                            }
                                            let _e1484 = phi_1627_;
                                            let _e1486 = phi_1628_;
                                            phi_1270_ = _e1484;
                                            phi_1273_ = _e1486;
                                        }
                                        let _e1488 = phi_1270_;
                                        let _e1490 = phi_1273_;
                                        local_26 = _e1488;
                                        local_27 = _e1490;
                                        continue;
                                    } else {
                                        break;
                                    }
                                    continuing {
                                        let _e2653 = local_26;
                                        phi_1269_ = _e2653;
                                        let _e2656 = local_27;
                                        phi_1272_ = _e2656;
                                        phi_1274_ = (_e1150 + 1u);
                                    }
                                }
                                let _e1493 = local_2;
                                let _e1495 = local_3;
                                let _e1498 = local_4;
                                let _e1500 = local_5;
                                let _e1505 = local_6;
                                let _e1507 = local_7;
                                let _e1512 = local_8;
                                let _e1515 = local_9;
                                phi_1641_ = clamp(max((abs(((_e1493 * _e1495) + (_e1498 * _e1500))) / max((_e1505 + _e1507), 0.000015258789f)), min(abs(_e1512), abs(_e1515))), 0f, 1f);
                                break;
                            }
                        }
                        let _e1521 = phi_1641_;
                        local_23 = (_e744 + _e1521);
                        continue;
                    } else {
                        break;
                    }
                    continuing {
                        let _e2619 = local_23;
                        phi_846_ = _e2619;
                        phi_849_ = (_e746 + 1u);
                    }
                }
                let _e1526 = local_10;
                if ((_e117 & 1u) != 0u) {
                    let _e1540 = _e111.xy;
                    let _e1541 = length(_e1540);
                    if (_e1541 > 0.0001f) {
                        phi_1668_ = (_e1540 / vec2(_e1541));
                    } else {
                        phi_1668_ = vec2<f32>(0f, 1f);
                    }
                    let _e1546 = phi_1668_;
                    phi_1684_ = mix(_e109, _e110, vec4(clamp((0.5f + (dot((_e738 - vec2<f32>(0.5f, 0.5f)), _e1546) / (2f * max((0.5f * (abs(_e1546.x) + abs(_e1546.y))), 0.0001f)))), 0f, 1f)));
                    phi_1685_ = true;
                } else {
                    let _e1531 = ((_e117 & 2u) != 0u);
                    phi_1659_ = _e109;
                    if _e1531 {
                        phi_1659_ = mix(_e109, _e110, vec4(clamp(length(((_e738 - vec2<f32>(0.5f, 0.5f)) * 2f)), 0f, 1f)));
                    }
                    let _e1539 = phi_1659_;
                    phi_1684_ = _e1539;
                    phi_1685_ = _e1531;
                }
                let _e1563 = phi_1684_;
                let _e1565 = phi_1685_;
                phi_1768_ = _e1563;
                if _e1565 {
                    let _e1570 = clamp(_e1563, vec4<f32>(0f, 0f, 0f, 0f), vec4<f32>(1f, 1f, 1f, 1f));
                    if (_e1570.x <= 0.0031308f) {
                        phi_1703_ = (_e1570.x * 12.92f);
                    } else {
                        phi_1703_ = ((1.055f * pow(max(_e1570.x, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e1579 = phi_1703_;
                    if (_e1570.y <= 0.0031308f) {
                        phi_1714_ = (_e1570.y * 12.92f);
                    } else {
                        phi_1714_ = ((1.055f * pow(max(_e1570.y, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e1588 = phi_1714_;
                    if (_e1570.z <= 0.0031308f) {
                        phi_1725_ = (_e1570.z * 12.92f);
                    } else {
                        phi_1725_ = ((1.055f * pow(max(_e1570.z, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e1597 = phi_1725_;
                    let _e1604 = clamp((vec4<f32>(_e1579, _e1588, _e1597, f32()).xyz + vec3(((fract((52.982918f * fract(dot(_e106, vec2<f32>(0.06711056f, 0.00583715f))))) - 0.5f) * 0.003921569f))), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                    if (_e1604.x <= 0.04045f) {
                        phi_1743_ = (_e1604.x * 0.07739938f);
                    } else {
                        phi_1743_ = pow(max(((_e1604.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e1613 = phi_1743_;
                    if (_e1604.y <= 0.04045f) {
                        phi_1754_ = (_e1604.y * 0.07739938f);
                    } else {
                        phi_1754_ = pow(max(((_e1604.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e1622 = phi_1754_;
                    if (_e1604.z <= 0.04045f) {
                        phi_1765_ = (_e1604.z * 0.07739938f);
                    } else {
                        phi_1765_ = pow(max(((_e1604.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e1631 = phi_1765_;
                    phi_1768_ = vec4<f32>(_e1613, _e1622, _e1631, _e1563.w);
                }
                let _e1635 = phi_1768_;
                phi_2661_ = (vec4<f32>(_e1635.x, _e1635.y, _e1635.z, 1f) * (_e1635.w * (_e1526 * select(1f, 0.25f, _e731))));
            }
            let _e2512 = phi_2661_;
            let _e2513 = (_e2512 * _e726);
            phi_2669_ = false;
            if ((_e117 & 2147483648u) != 0u) {
                phi_2669_ = (_e2513.w > 0.00001f);
            }
            let _e2519 = phi_2669_;
            phi_2713_ = _e2513;
            if _e2519 {
                let _e2524 = clamp((_e2513.xyz / vec3(_e2513.w)), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                if (_e2524.x <= 0.0031308f) {
                    phi_2687_ = (_e2524.x * 12.92f);
                } else {
                    phi_2687_ = ((1.055f * pow(max(_e2524.x, 0f), 0.41666666f)) - 0.055f);
                }
                let _e2533 = phi_2687_;
                if (_e2524.y <= 0.0031308f) {
                    phi_2698_ = (_e2524.y * 12.92f);
                } else {
                    phi_2698_ = ((1.055f * pow(max(_e2524.y, 0f), 0.41666666f)) - 0.055f);
                }
                let _e2542 = phi_2698_;
                if (_e2524.z <= 0.0031308f) {
                    phi_2709_ = (_e2524.z * 12.92f);
                } else {
                    phi_2709_ = ((1.055f * pow(max(_e2524.z, 0f), 0.41666666f)) - 0.055f);
                }
                let _e2551 = phi_2709_;
                let _e2553 = (vec3<f32>(_e2533, _e2542, _e2551) * _e2513.w);
                phi_2713_ = vec4<f32>(_e2553.x, _e2553.y, _e2553.z, _e2513.w);
            }
            let _e2560 = phi_2713_;
            phi_2714_ = _e2560;
            break;
        }
    }
    let _e2562 = phi_2714_;
    outvarSV_Target0_ = _e2562;
    return;
}

@fragment
fn ps_main(@location(0) invarTEXCOORD0_: vec2<f32>, @location(1) @interpolate(flat) invarTEXCOORD1_: vec4<f32>, @location(2) @interpolate(flat) invarTEXCOORD2_: vec4<f32>, @location(3) @interpolate(flat) invarTEXCOORD3_: vec4<f32>, @location(4) @interpolate(flat) invarTEXCOORD4_: vec4<f32>, @location(5) @interpolate(flat) invarTEXCOORD5_: vec4<f32>, @location(6) @interpolate(flat) invarTEXCOORD6_: vec4<u32>, @location(7) @interpolate(flat) invarTEXCOORD7_: vec2<f32>, @location(8) @interpolate(flat) invarTEXCOORD8_: vec2<u32>) -> @location(0) vec4<f32> {
    invarTEXCOORD0_1 = invarTEXCOORD0_;
    invarTEXCOORD1_1 = invarTEXCOORD1_;
    invarTEXCOORD2_1 = invarTEXCOORD2_;
    invarTEXCOORD3_1 = invarTEXCOORD3_;
    invarTEXCOORD4_1 = invarTEXCOORD4_;
    invarTEXCOORD5_1 = invarTEXCOORD5_;
    invarTEXCOORD6_1 = invarTEXCOORD6_;
    invarTEXCOORD7_1 = invarTEXCOORD7_;
    invarTEXCOORD8_1 = invarTEXCOORD8_;
    ps_main_1();
    let _e19 = outvarSV_Target0_;
    return _e19;
}
