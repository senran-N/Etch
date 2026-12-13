// HLSL source SHA-256 9ea5c22aa81f7c2a1b98437772fc2c27e863bfb352afd46d16037349bad2fb72
struct ClipShapeGpu {
    bounds: vec4<f32>,
    radii: vec4<f32>,
    meta_: vec4<u32>,
    mask_params: vec4<f32>,
}

struct type_u002e_StructuredBuffer_u002e_ClipShapeGpu {
    member: array<ClipShapeGpu>,
}

struct type_u002e_StructuredBuffer_u002e_v4uint {
    member: array<vec4<u32>>,
}

struct type_u002e_StructuredBuffer_u002e_v2uint {
    member: array<vec2<u32>>,
}

@group(2) @binding(0)
var g_mask_tex: texture_2d<f32>;
@group(2) @binding(1)
var g_mask_smp: sampler;
@group(2) @binding(2)
var<storage> g_clip_shapes: type_u002e_StructuredBuffer_u002e_ClipShapeGpu;
@group(2) @binding(3)
var<storage> g_slug_curves: type_u002e_StructuredBuffer_u002e_v4uint;
@group(2) @binding(4)
var<storage> g_slug_bands: type_u002e_StructuredBuffer_u002e_v2uint;
var<private> in_u002e_var_u002e_TEXCOORD0_1: vec2<f32>;
var<private> in_u002e_var_u002e_TEXCOORD1_1: vec4<f32>;
var<private> in_u002e_var_u002e_TEXCOORD2_1: vec4<f32>;
var<private> in_u002e_var_u002e_TEXCOORD3_1: vec4<f32>;
var<private> in_u002e_var_u002e_TEXCOORD4_1: vec4<f32>;
var<private> in_u002e_var_u002e_TEXCOORD5_1: vec4<f32>;
var<private> in_u002e_var_u002e_TEXCOORD6_1: vec4<u32>;
var<private> in_u002e_var_u002e_TEXCOORD7_1: vec2<f32>;
var<private> in_u002e_var_u002e_TEXCOORD8_1: vec2<u32>;
var<private> out_u002e_var_u002e_SV_Target0_: vec4<f32>;

fn ps_main_1() {
    var kRgss: array<vec2<f32>, 4>;
    var phi_188_: bool;
    var phi_211_: vec2<f32>;
    var phi_219_: f32;
    var phi_282_: vec4<f32>;
    var phi_284_: vec4<f32>;
    var phi_285_: f32;
    var phi_294_: bool;
    var phi_341_: f32;
    var phi_347_: f32;
    var phi_348_: f32;
    var phi_349_: f32;
    var phi_351_: f32;
    var phi_354_: f32;
    var phi_356_: u32;
    var phi_480_: f32;
    var phi_481_: f32;
    var phi_505_: f32;
    var phi_506_: f32;
    var phi_510_: f32;
    var phi_530_: vec2<f32>;
    var phi_538_: f32;
    var phi_601_: vec4<f32>;
    var phi_603_: vec4<f32>;
    var phi_604_: f32;
    var phi_613_: bool;
    var phi_660_: f32;
    var phi_666_: f32;
    var phi_667_: f32;
    var phi_671_: f32;
    var phi_742_: f32;
    var phi_754_: f32;
    var phi_764_: f32;
    var phi_776_: f32;
    var phi_352_: f32;
    var phi_355_: f32;
    var local: f32;
    var local_1: f32;
    var phi_789_: bool;
    var phi_805_: f32;
    var phi_819_: vec2<f32>;
    var phi_830_: f32;
    var phi_833_: u32;
    var phi_845_: vec2<f32>;
    var phi_859_: bool;
    var phi_884_: f32;
    var phi_887_: f32;
    var phi_889_: u32;
    var phi_1061_: f32;
    var phi_1062_: f32;
    var phi_1063_: f32;
    var phi_1090_: f32;
    var phi_1091_: f32;
    var phi_1104_: f32;
    var phi_1105_: f32;
    var phi_885_: f32;
    var phi_888_: f32;
    var phi_1115_: f32;
    var phi_1118_: f32;
    var phi_1120_: u32;
    var phi_1292_: f32;
    var phi_1293_: f32;
    var phi_1294_: f32;
    var phi_1321_: f32;
    var phi_1322_: f32;
    var phi_1335_: f32;
    var phi_1336_: f32;
    var phi_1116_: f32;
    var phi_1119_: f32;
    var local_2: f32;
    var local_3: f32;
    var local_4: f32;
    var local_5: f32;
    var local_6: f32;
    var local_7: f32;
    var local_8: f32;
    var local_9: f32;
    var phi_1349_: f32;
    var local_10: f32;
    var phi_1367_: vec4<f32>;
    var phi_1376_: vec2<f32>;
    var phi_1392_: vec4<f32>;
    var phi_1393_: bool;
    var phi_1411_: f32;
    var phi_1422_: f32;
    var phi_1433_: f32;
    var phi_1451_: f32;
    var phi_1462_: f32;
    var phi_1473_: f32;
    var phi_1476_: vec4<f32>;
    var phi_1506_: f32;
    var phi_1509_: u32;
    var phi_1521_: vec2<f32>;
    var phi_1535_: bool;
    var phi_1560_: f32;
    var phi_1563_: f32;
    var phi_1565_: u32;
    var phi_1737_: f32;
    var phi_1738_: f32;
    var phi_1739_: f32;
    var phi_1766_: f32;
    var phi_1767_: f32;
    var phi_1780_: f32;
    var phi_1781_: f32;
    var phi_1561_: f32;
    var phi_1564_: f32;
    var phi_1791_: f32;
    var phi_1794_: f32;
    var phi_1796_: u32;
    var phi_1968_: f32;
    var phi_1969_: f32;
    var phi_1970_: f32;
    var phi_1997_: f32;
    var phi_1998_: f32;
    var phi_2011_: f32;
    var phi_2012_: f32;
    var phi_1792_: f32;
    var phi_1795_: f32;
    var local_11: f32;
    var local_12: f32;
    var local_13: f32;
    var local_14: f32;
    var local_15: f32;
    var local_16: f32;
    var local_17: f32;
    var local_18: f32;
    var phi_2025_: f32;
    var local_19: f32;
    var phi_2040_: f32;
    var phi_2059_: vec4<f32>;
    var phi_2085_: f32;
    var phi_2093_: vec4<f32>;
    var phi_2101_: bool;
    var phi_2119_: f32;
    var phi_2130_: f32;
    var phi_2141_: f32;
    var phi_2145_: vec4<f32>;
    var phi_2146_: vec4<f32>;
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

    let _e110 = in_u002e_var_u002e_TEXCOORD0_1;
    let _e111 = in_u002e_var_u002e_TEXCOORD1_1;
    let _e112 = in_u002e_var_u002e_TEXCOORD2_1;
    let _e113 = in_u002e_var_u002e_TEXCOORD3_1;
    let _e114 = in_u002e_var_u002e_TEXCOORD4_1;
    let _e115 = in_u002e_var_u002e_TEXCOORD5_1;
    let _e116 = in_u002e_var_u002e_TEXCOORD7_1;
    switch i32(0u) {
        default: {
            let _e119 = in_u002e_var_u002e_TEXCOORD6_1[0i];
            let _e121 = in_u002e_var_u002e_TEXCOORD6_1[1i];
            let _e123 = in_u002e_var_u002e_TEXCOORD6_1[3i];
            let _e124 = bitcast<f32>(_e123);
            let _e128 = in_u002e_var_u002e_TEXCOORD6_1[2i];
            let _e129 = _e112.zw;
            let _e130 = _e112.xy;
            let _e133 = (max((_e129 - _e130), vec2<f32>(0f, 0f)) * 0.5f);
            let _e136 = (_e110 - ((_e130 + _e129) * 0.5f));
            phi_188_ = false;
            if ((_e121 & 4u) != 0u) {
                phi_188_ = (_e124 != 0f);
            }
            let _e139 = phi_188_;
            if _e139 {
                let _e148 = vec4(abs(_e124));
                switch i32(0u) {
                    default: {
                        if (_e136.x > 0f) {
                            phi_211_ = _e148.zy;
                        } else {
                            phi_211_ = _e148.wx;
                        }
                        let _e156 = phi_211_;
                        if (_e136.y > 0f) {
                            phi_219_ = _e156.x;
                        } else {
                            phi_219_ = _e156.y;
                        }
                        let _e162 = phi_219_;
                        let _e166 = clamp(_e162, 0f, min(_e133.x, _e133.y));
                        let _e170 = ((abs(_e136) - _e133) + vec2(_e166));
                        if (min(_e170.x, _e170.y) <= 0f) {
                            phi_284_ = vec4<f32>(1f, 0f, 0f, 0f);
                            phi_285_ = (max(_e170.x, _e170.y) - _e166);
                            break;
                        }
                        if (_e166 == 0f) {
                            phi_284_ = vec4<f32>(1f, 0f, 0f, 0f);
                            phi_285_ = length(_e170);
                            break;
                        }
                        let _e179 = max(_e166, 1f);
                        if (_e124 < 0f) {
                            let _e183 = sqrt(length((_e170 * _e170)));
                            if (_e183 < 0.001f) {
                                phi_284_ = vec4<f32>(1f, 0f, 0f, 0f);
                                phi_285_ = (_e183 - _e166);
                                break;
                            }
                            let _e187 = (_e170 / vec2(_e183));
                            let _e189 = ((_e187 * _e187) * _e187);
                            let _e191 = inverseSqrt(dot(_e189, _e189));
                            let _e202 = (_e189 * _e191);
                            phi_284_ = vec4<f32>(_e202.x, _e202.y, (((((3f / _e179) * (((_e187.x * _e187.x) * _e187.y) * _e187.y)) * _e191) * _e191) * _e191), 0f);
                            phi_285_ = ((_e183 - _e166) * _e191);
                            break;
                        }
                        let _e208 = length(_e170);
                        phi_282_ = vec4<f32>(1f, 0f, 0f, 0f);
                        if (_e208 > 0.00001f) {
                            let _e211 = (_e170 / vec2(_e208));
                            phi_282_ = vec4<f32>(_e211.x, _e211.y, (1f / _e179), 0f);
                        }
                        let _e216 = phi_282_;
                        phi_284_ = _e216;
                        phi_285_ = (_e208 - _e166);
                        break;
                    }
                }
                let _e219 = phi_284_;
                let _e221 = phi_285_;
                switch i32(0u) {
                    default: {
                        phi_294_ = true;
                        if (_e219.z != 0f) {
                            phi_294_ = (abs(_e221) >= 0.75f);
                        }
                        let _e228 = phi_294_;
                        if _e228 {
                            phi_348_ = clamp((0.5f - _e221), 0f, 1f);
                            break;
                        }
                        let _e233 = max(_e219.x, _e219.y);
                        let _e234 = min(_e219.x, _e219.y);
                        let _e236 = (0.5f * (_e233 + _e234));
                        let _e238 = max((_e233 * _e234), 0.00000001f);
                        let _e240 = abs(_e221);
                        let _e244 = min((1f / _e233), (max((_e236 - _e240), 0f) / _e238));
                        let _e249 = (((0.5f - (_e234 * _e240)) / _e233) - (0.5f * _e244));
                        let _e259 = (_e221 + (((0.5f * _e219.z) * (((_e244 * _e244) * 0.083333336f) + (_e249 * _e249))) * clamp((_e244 * 64f), 0f, 1f)));
                        let _e262 = max((_e236 - abs(_e259)), 0f);
                        if (_e262 < _e234) {
                            phi_341_ = ((_e262 * _e262) / (2f * _e238));
                        } else {
                            phi_341_ = ((_e262 - (0.5f * _e234)) / _e233);
                        }
                        let _e271 = phi_341_;
                        if (_e259 < 0f) {
                            phi_347_ = (1f - _e271);
                        } else {
                            phi_347_ = _e271;
                        }
                        let _e275 = phi_347_;
                        phi_348_ = _e275;
                        break;
                    }
                }
                let _e277 = phi_348_;
                phi_349_ = _e277;
            } else {
                let _e141 = (abs(_e136) - _e133);
                phi_349_ = clamp((0.5f - max(_e141.x, _e141.y)), 0f, 1f);
            }
            let _e279 = phi_349_;
            phi_351_ = 1f;
            phi_354_ = _e279;
            phi_356_ = _e128;
            loop {
                let _e281 = phi_351_;
                let _e283 = phi_354_;
                let _e285 = phi_356_;
                local = _e283;
                local_1 = _e281;
                if (_e285 != 0u) {
                    let _e290 = g_clip_shapes.member[_e285].bounds;
                    let _e294 = g_clip_shapes.member[_e285].radii;
                    let _e298 = g_clip_shapes.member[_e285].meta_;
                    let _e302 = g_clip_shapes.member[_e285].mask_params;
                    let _e306 = ((_e298.y >> u32(1u)) & 7u);
                    let _e308 = ((_e298.y & 16u) != 0u);
                    if (_e306 == 0u) {
                        let _e447 = (_e290.zw * 0.5f);
                        let _e450 = ((_e110 - _e290.xy) - _e447);
                        switch i32(0u) {
                            default: {
                                if (_e450.x > 0f) {
                                    phi_530_ = _e294.zy;
                                } else {
                                    phi_530_ = _e294.wx;
                                }
                                let _e459 = phi_530_;
                                if (_e450.y > 0f) {
                                    phi_538_ = _e459.x;
                                } else {
                                    phi_538_ = _e459.y;
                                }
                                let _e465 = phi_538_;
                                let _e469 = clamp(_e465, 0f, min(_e447.x, _e447.y));
                                let _e473 = ((abs(_e450) - _e447) + vec2(_e469));
                                if (min(_e473.x, _e473.y) <= 0f) {
                                    phi_603_ = vec4<f32>(1f, 0f, 0f, 0f);
                                    phi_604_ = (max(_e473.x, _e473.y) - _e469);
                                    break;
                                }
                                if (_e469 == 0f) {
                                    phi_603_ = vec4<f32>(1f, 0f, 0f, 0f);
                                    phi_604_ = length(_e473);
                                    break;
                                }
                                let _e482 = max(_e469, 1f);
                                if ((_e298.y & 1u) != 0u) {
                                    let _e486 = sqrt(length((_e473 * _e473)));
                                    if (_e486 < 0.001f) {
                                        phi_603_ = vec4<f32>(1f, 0f, 0f, 0f);
                                        phi_604_ = (_e486 - _e469);
                                        break;
                                    }
                                    let _e490 = (_e473 / vec2(_e486));
                                    let _e492 = ((_e490 * _e490) * _e490);
                                    let _e494 = inverseSqrt(dot(_e492, _e492));
                                    let _e505 = (_e492 * _e494);
                                    phi_603_ = vec4<f32>(_e505.x, _e505.y, (((((3f / _e482) * (((_e490.x * _e490.x) * _e490.y) * _e490.y)) * _e494) * _e494) * _e494), 0f);
                                    phi_604_ = ((_e486 - _e469) * _e494);
                                    break;
                                }
                                let _e511 = length(_e473);
                                phi_601_ = vec4<f32>(1f, 0f, 0f, 0f);
                                if (_e511 > 0.00001f) {
                                    let _e514 = (_e473 / vec2(_e511));
                                    phi_601_ = vec4<f32>(_e514.x, _e514.y, (1f / _e482), 0f);
                                }
                                let _e519 = phi_601_;
                                phi_603_ = _e519;
                                phi_604_ = (_e511 - _e469);
                                break;
                            }
                        }
                        let _e522 = phi_603_;
                        let _e524 = phi_604_;
                        switch i32(0u) {
                            default: {
                                phi_613_ = true;
                                if (_e522.z != 0f) {
                                    phi_613_ = (abs(_e524) >= 0.75f);
                                }
                                let _e531 = phi_613_;
                                if _e531 {
                                    phi_667_ = clamp((0.5f - _e524), 0f, 1f);
                                    break;
                                }
                                let _e536 = max(_e522.x, _e522.y);
                                let _e537 = min(_e522.x, _e522.y);
                                let _e539 = (0.5f * (_e536 + _e537));
                                let _e541 = max((_e536 * _e537), 0.00000001f);
                                let _e543 = abs(_e524);
                                let _e547 = min((1f / _e536), (max((_e539 - _e543), 0f) / _e541));
                                let _e552 = (((0.5f - (_e537 * _e543)) / _e536) - (0.5f * _e547));
                                let _e562 = (_e524 + (((0.5f * _e522.z) * (((_e547 * _e547) * 0.083333336f) + (_e552 * _e552))) * clamp((_e547 * 64f), 0f, 1f)));
                                let _e565 = max((_e539 - abs(_e562)), 0f);
                                if (_e565 < _e537) {
                                    phi_660_ = ((_e565 * _e565) / (2f * _e541));
                                } else {
                                    phi_660_ = ((_e565 - (0.5f * _e537)) / _e536);
                                }
                                let _e574 = phi_660_;
                                if (_e562 < 0f) {
                                    phi_666_ = (1f - _e574);
                                } else {
                                    phi_666_ = _e574;
                                }
                                let _e578 = phi_666_;
                                phi_667_ = _e578;
                                break;
                            }
                        }
                        let _e580 = phi_667_;
                        phi_671_ = _e580;
                        if _e308 {
                            phi_671_ = (1f - _e580);
                        }
                        let _e583 = phi_671_;
                        let _e601 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e298.z & 65535u)).x), ((((_e298.z & 32768u) << u32(16u)) | 2139095040u) | ((_e298.z & 1023u) << u32(13u))), ((_e298.z & 32767u) > 31744u)));
                        let _e603 = (_e298.z >> u32(16u));
                        let _e619 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e603 & 65535u)).x), ((((_e603 & 32768u) << u32(16u)) | 2139095040u) | ((_e603 & 1023u) << u32(13u))), ((_e603 & 32767u) > 31744u)));
                        let _e636 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e298.w & 65535u)).x), ((((_e298.w & 32768u) << u32(16u)) | 2139095040u) | ((_e298.w & 1023u) << u32(13u))), ((_e298.w & 32767u) > 31744u)));
                        let _e638 = (_e298.w >> u32(16u));
                        let _e654 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e638 & 65535u)).x), ((((_e638 & 32768u) << u32(16u)) | 2139095040u) | ((_e638 & 1023u) << u32(13u))), ((_e638 & 32767u) > 31744u)));
                        phi_742_ = _e281;
                        if (_e601 > 0f) {
                            let _e657 = in_u002e_var_u002e_TEXCOORD0_1[1i];
                            phi_742_ = (_e281 * smoothstep(0f, _e601, (_e657 - _e290.y)));
                        }
                        let _e663 = phi_742_;
                        phi_754_ = _e663;
                        if (_e619 > 0f) {
                            let _e669 = in_u002e_var_u002e_TEXCOORD0_1[1i];
                            phi_754_ = (_e663 * smoothstep(0f, _e619, ((_e290.y + _e290.w) - _e669)));
                        }
                        let _e674 = phi_754_;
                        phi_764_ = _e674;
                        if (_e636 > 0f) {
                            let _e677 = in_u002e_var_u002e_TEXCOORD0_1[0i];
                            phi_764_ = (_e674 * smoothstep(0f, _e636, (_e677 - _e290.x)));
                        }
                        let _e683 = phi_764_;
                        phi_776_ = _e683;
                        if (_e654 > 0f) {
                            let _e689 = in_u002e_var_u002e_TEXCOORD0_1[0i];
                            phi_776_ = (_e683 * smoothstep(0f, _e654, ((_e290.x + _e290.z) - _e689)));
                        }
                        let _e694 = phi_776_;
                        phi_352_ = _e694;
                        phi_355_ = min(_e283, _e583);
                    } else {
                        let _e328 = (_e298.z >> u32(16u));
                        let _e361 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e298.w & 65535u)).x), ((((_e298.w & 32768u) << u32(16u)) | 2139095040u) | ((_e298.w & 1023u) << u32(13u))), ((_e298.w & 32767u) > 31744u)));
                        let _e363 = (_e298.w >> u32(16u));
                        let _e379 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e363 & 65535u)).x), ((((_e363 & 32768u) << u32(16u)) | 2139095040u) | ((_e363 & 1023u) << u32(13u))), ((_e363 & 32767u) > 31744u)));
                        if (_e306 == 1u) {
                            let _e422 = clamp(((dot(_e110, _e302.xy) - _e302.z) * _e302.w), 0f, 1f);
                            switch i32(0u) {
                                default: {
                                    let _e424 = (_e379 - _e361);
                                    if (abs(_e424) > 0.00001f) {
                                        let _e429 = clamp(((_e422 - _e361) / _e424), 0f, 1f);
                                        phi_505_ = ((_e429 * _e429) * (3f - (2f * _e429)));
                                        break;
                                    }
                                    phi_505_ = select(0f, 1f, (_e422 >= _e361));
                                    break;
                                }
                            }
                            let _e437 = phi_505_;
                            phi_506_ = _e437;
                        } else {
                            if (_e306 == 2u) {
                                let _e398 = length(((_e110 - _e302.xy) * _e302.zw));
                                switch i32(0u) {
                                    default: {
                                        let _e400 = (_e379 - _e361);
                                        if (abs(_e400) > 0.00001f) {
                                            let _e405 = clamp(((_e398 - _e361) / _e400), 0f, 1f);
                                            phi_480_ = ((_e405 * _e405) * (3f - (2f * _e405)));
                                            break;
                                        }
                                        phi_480_ = select(0f, 1f, (_e398 >= _e361));
                                        break;
                                    }
                                }
                                let _e413 = phi_480_;
                                phi_481_ = _e413;
                            } else {
                                let _e391 = textureSampleLevel(g_mask_tex, g_mask_smp, mix(_e302.xy, _e302.zw, clamp(((_e110 - _e290.xy) / max(_e290.zw, vec2<f32>(0.0001f, 0.0001f))), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f))), 0f);
                                phi_481_ = (1f - _e391.w);
                            }
                            let _e415 = phi_481_;
                            phi_506_ = _e415;
                        }
                        let _e439 = phi_506_;
                        phi_510_ = _e439;
                        if _e308 {
                            phi_510_ = (1f - _e439);
                        }
                        let _e442 = phi_510_;
                        phi_352_ = (_e281 * clamp(mix(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e298.z & 65535u)).x), ((((_e298.z & 32768u) << u32(16u)) | 2139095040u) | ((_e298.z & 1023u) << u32(13u))), ((_e298.z & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e328 & 65535u)).x), ((((_e328 & 32768u) << u32(16u)) | 2139095040u) | ((_e328 & 1023u) << u32(13u))), ((_e328 & 32767u) > 31744u))), _e442), 0f, 1f));
                        phi_355_ = _e283;
                    }
                    let _e696 = phi_352_;
                    let _e698 = phi_355_;
                    local_20 = _e696;
                    local_21 = _e698;
                    local_22 = _e298.x;
                    continue;
                } else {
                    break;
                }
                continuing {
                    let _e2148 = local_20;
                    phi_351_ = _e2148;
                    let _e2151 = local_21;
                    phi_354_ = _e2151;
                    let _e2154 = local_22;
                    phi_356_ = _e2154;
                }
            }
            let _e701 = local;
            let _e703 = local_1;
            let _e704 = (_e701 * _e703);
            let _e706 = max(_e111.zw, vec2<f32>(0.0001f, 0.0001f));
            let _e707 = (_e706 * 0.5f);
            let _e709 = (_e111.xy + _e707);
            let _e710 = (_e110 - _e709);
            let _e711 = (_e119 == 4u);
            phi_789_ = false;
            if _e711 {
                phi_789_ = ((_e121 & 32u) != 0u);
            }
            let _e715 = phi_789_;
            phi_805_ = _e704;
            if _e715 {
                let _e718 = (_e709.x + dot(_e116, _e710));
                let _e720 = in_u002e_var_u002e_TEXCOORD5_1[0i];
                let _e723 = in_u002e_var_u002e_TEXCOORD5_1[1i];
                phi_805_ = (_e704 * clamp((0.5f + min((_e718 - _e720), (_e723 - _e718))), 0f, 1f));
            }
            let _e730 = phi_805_;
            if (_e730 <= 0f) {
                phi_2146_ = vec4<f32>(0f, 0f, 0f, 0f);
                break;
            }
            kRgss = array<vec2<f32>, 4>(vec2<f32>(-0.125f, -0.375f), vec2<f32>(0.375f, -0.125f), vec2<f32>(0.125f, 0.375f), vec2<f32>(-0.375f, 0.125f));
            let _e735 = (min(_e706.x, _e706.y) < 42f);
            let _e736 = select(1u, 4u, _e735);
            let _e737 = (vec2<f32>(1f, 1f) / _e706);
            if _e735 {
                phi_819_ = (_e706 * 2f);
            } else {
                phi_819_ = _e706;
            }
            let _e740 = phi_819_;
            if _e711 {
                let _e1432 = in_u002e_var_u002e_TEXCOORD7_1[0i];
                let _e1436 = in_u002e_var_u002e_TEXCOORD7_1[1i];
                let _e1439 = ((_e1432 * _e710.x) + (_e1436 * _e710.y));
                let _e1443 = ((-(_e1436) * _e710.x) + (_e1432 * _e710.y));
                let _e1451 = vec2<f32>(((_e1439 + _e707.x) / _e706.x), (1f - ((_e1443 + _e707.y) / _e706.y)));
                phi_1506_ = 0f;
                phi_1509_ = 0u;
                loop {
                    let _e1453 = phi_1506_;
                    let _e1455 = phi_1509_;
                    local_19 = _e1453;
                    if (_e1455 < _e736) {
                        if _e735 {
                            let _e1458 = kRgss[_e1455];
                            phi_1521_ = (_e1451 + (_e1458 * _e737));
                        } else {
                            phi_1521_ = _e1451;
                        }
                        let _e1462 = phi_1521_;
                        let _e1464 = in_u002e_var_u002e_TEXCOORD8_1[0i];
                        let _e1466 = in_u002e_var_u002e_TEXCOORD8_1[1i];
                        switch i32(0u) {
                            default: {
                                let _e1468 = (_e1466 & 65535u);
                                let _e1471 = ((_e1466 >> u32(16u)) & 65535u);
                                phi_1535_ = true;
                                if (_e1468 != 0u) {
                                    phi_1535_ = (_e1471 == 0u);
                                }
                                let _e1475 = phi_1535_;
                                if _e1475 {
                                    phi_2025_ = 0f;
                                    break;
                                }
                                let _e1495 = g_slug_bands.member[((_e1464 + bitcast<u32>(clamp(i32((_e1462.y * f32(_e1468))), 0i, (bitcast<i32>(_e1468) - 1i)))) * 2u)];
                                phi_1560_ = 0f;
                                phi_1563_ = 0f;
                                phi_1565_ = 0u;
                                loop {
                                    let _e1499 = phi_1560_;
                                    let _e1501 = phi_1563_;
                                    let _e1503 = phi_1565_;
                                    local_11 = _e1501;
                                    local_12 = _e1499;
                                    local_15 = _e1499;
                                    local_17 = _e1501;
                                    if (_e1503 < _e1495.x) {
                                        let _e1511 = g_slug_bands.member[(((_e1464 + _e1495.y) + _e1503) * 2u)][0i];
                                        let _e1514 = g_slug_curves.member[_e1511];
                                        let _e1533 = (_e1514.x >> u32(16u));
                                        let _e1551 = (vec2<f32>(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e1514.x & 65535u)).x), ((((_e1514.x & 32768u) << u32(16u)) | 2139095040u) | ((_e1514.x & 1023u) << u32(13u))), ((_e1514.x & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e1533 & 65535u)).x), ((((_e1533 & 32768u) << u32(16u)) | 2139095040u) | ((_e1533 & 1023u) << u32(13u))), ((_e1533 & 32767u) > 31744u)))) - _e1462);
                                        let _e1570 = (_e1514.y >> u32(16u));
                                        let _e1588 = (vec2<f32>(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e1514.y & 65535u)).x), ((((_e1514.y & 32768u) << u32(16u)) | 2139095040u) | ((_e1514.y & 1023u) << u32(13u))), ((_e1514.y & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e1570 & 65535u)).x), ((((_e1570 & 32768u) << u32(16u)) | 2139095040u) | ((_e1570 & 1023u) << u32(13u))), ((_e1570 & 32767u) > 31744u)))) - _e1462);
                                        let _e1607 = (_e1514.z >> u32(16u));
                                        let _e1625 = (vec2<f32>(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e1514.z & 65535u)).x), ((((_e1514.z & 32768u) << u32(16u)) | 2139095040u) | ((_e1514.z & 1023u) << u32(13u))), ((_e1514.z & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e1607 & 65535u)).x), ((((_e1607 & 32768u) << u32(16u)) | 2139095040u) | ((_e1607 & 1023u) << u32(13u))), ((_e1607 & 32767u) > 31744u)))) - _e1462);
                                        if ((max(max(_e1551.x, _e1588.x), _e1625.x) * _e740.x) < -0.5f) {
                                            break;
                                        }
                                        let _e1654 = (11892u >> u32(((((bitcast<u32>(_e1625.y) >> u32(29u)) & 4u) | ((((bitcast<u32>(_e1588.y) >> u32(30u)) & 2u) | ((bitcast<u32>(_e1551.y) >> u32(31u)) & 4294967293u)) & 4294967291u)) & 31u)));
                                        let _e1655 = (_e1654 & 257u);
                                        phi_1561_ = _e1499;
                                        phi_1564_ = _e1501;
                                        if (_e1655 != 0u) {
                                            let _e1657 = vec4<f32>(_e1551.x, _e1551.y, _e1588.x, _e1588.y);
                                            let _e1658 = _e1657.xy;
                                            let _e1659 = _e1657.zw;
                                            let _e1662 = ((_e1658 - (_e1659 * 2f)) + _e1625);
                                            let _e1663 = (_e1658 - _e1659);
                                            if (abs(_e1662.y) < 0.000015258789f) {
                                                if (abs(_e1663.y) > 0.000001f) {
                                                    phi_1737_ = clamp((_e1551.y * (0.5f / _e1663.y)), -10000f, 10000f);
                                                } else {
                                                    phi_1737_ = 0.5f;
                                                }
                                                let _e1685 = phi_1737_;
                                                phi_1738_ = _e1685;
                                                phi_1739_ = _e1685;
                                            } else {
                                                let _e1667 = (1f / _e1662.y);
                                                let _e1673 = sqrt(max(((_e1663.y * _e1663.y) - (_e1662.y * _e1551.y)), 0f));
                                                phi_1738_ = ((_e1663.y + _e1673) * _e1667);
                                                phi_1739_ = ((_e1663.y - _e1673) * _e1667);
                                            }
                                            let _e1687 = phi_1738_;
                                            let _e1689 = phi_1739_;
                                            let _e1693 = (_e1663.x * 2f);
                                            let _e1702 = (vec2<f32>(((((_e1662.x * _e1689) - _e1693) * _e1689) + _e1551.x), ((((_e1662.x * _e1687) - _e1693) * _e1687) + _e1551.x)) * _e740.x);
                                            phi_1766_ = _e1499;
                                            phi_1767_ = _e1501;
                                            if ((_e1654 & 1u) != 0u) {
                                                phi_1766_ = max(_e1499, clamp((1f - (abs(_e1702.x) * 2f)), 0f, 1f));
                                                phi_1767_ = (_e1501 + clamp((_e1702.x + 0.5f), 0f, 1f));
                                            }
                                            let _e1715 = phi_1766_;
                                            let _e1717 = phi_1767_;
                                            phi_1780_ = _e1715;
                                            phi_1781_ = _e1717;
                                            if (_e1655 > 1u) {
                                                phi_1780_ = max(_e1715, clamp((1f - (abs(_e1702.y) * 2f)), 0f, 1f));
                                                phi_1781_ = (_e1717 - clamp((_e1702.y + 0.5f), 0f, 1f));
                                            }
                                            let _e1729 = phi_1780_;
                                            let _e1731 = phi_1781_;
                                            phi_1561_ = _e1729;
                                            phi_1564_ = _e1731;
                                        }
                                        let _e1733 = phi_1561_;
                                        let _e1735 = phi_1564_;
                                        local_29 = _e1733;
                                        local_30 = _e1735;
                                        continue;
                                    } else {
                                        break;
                                    }
                                    continuing {
                                        let _e2248 = local_29;
                                        phi_1560_ = _e2248;
                                        let _e2251 = local_30;
                                        phi_1563_ = _e2251;
                                        phi_1565_ = (_e1503 + 1u);
                                    }
                                }
                                let _e1743 = g_slug_bands.member[(((_e1464 + _e1468) + bitcast<u32>(clamp(i32((_e1462.x * f32(_e1471))), 0i, (bitcast<i32>(_e1471) - 1i)))) * 2u)];
                                phi_1791_ = 0f;
                                phi_1794_ = 0f;
                                phi_1796_ = 0u;
                                loop {
                                    let _e1747 = phi_1791_;
                                    let _e1749 = phi_1794_;
                                    let _e1751 = phi_1796_;
                                    local_13 = _e1749;
                                    local_14 = _e1747;
                                    local_16 = _e1747;
                                    local_18 = _e1749;
                                    if (_e1751 < _e1743.x) {
                                        let _e1759 = g_slug_bands.member[(((_e1464 + _e1743.y) + _e1751) * 2u)][0i];
                                        let _e1762 = g_slug_curves.member[_e1759];
                                        let _e1781 = (_e1762.x >> u32(16u));
                                        let _e1799 = (vec2<f32>(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e1762.x & 65535u)).x), ((((_e1762.x & 32768u) << u32(16u)) | 2139095040u) | ((_e1762.x & 1023u) << u32(13u))), ((_e1762.x & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e1781 & 65535u)).x), ((((_e1781 & 32768u) << u32(16u)) | 2139095040u) | ((_e1781 & 1023u) << u32(13u))), ((_e1781 & 32767u) > 31744u)))) - _e1462);
                                        let _e1818 = (_e1762.y >> u32(16u));
                                        let _e1836 = (vec2<f32>(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e1762.y & 65535u)).x), ((((_e1762.y & 32768u) << u32(16u)) | 2139095040u) | ((_e1762.y & 1023u) << u32(13u))), ((_e1762.y & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e1818 & 65535u)).x), ((((_e1818 & 32768u) << u32(16u)) | 2139095040u) | ((_e1818 & 1023u) << u32(13u))), ((_e1818 & 32767u) > 31744u)))) - _e1462);
                                        let _e1855 = (_e1762.z >> u32(16u));
                                        let _e1873 = (vec2<f32>(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e1762.z & 65535u)).x), ((((_e1762.z & 32768u) << u32(16u)) | 2139095040u) | ((_e1762.z & 1023u) << u32(13u))), ((_e1762.z & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e1855 & 65535u)).x), ((((_e1855 & 32768u) << u32(16u)) | 2139095040u) | ((_e1855 & 1023u) << u32(13u))), ((_e1855 & 32767u) > 31744u)))) - _e1462);
                                        if ((max(max(_e1799.y, _e1836.y), _e1873.y) * _e740.y) < -0.5f) {
                                            break;
                                        }
                                        let _e1902 = (11892u >> u32(((((bitcast<u32>(_e1873.x) >> u32(29u)) & 4u) | ((((bitcast<u32>(_e1836.x) >> u32(30u)) & 2u) | ((bitcast<u32>(_e1799.x) >> u32(31u)) & 4294967293u)) & 4294967291u)) & 31u)));
                                        let _e1903 = (_e1902 & 257u);
                                        phi_1792_ = _e1747;
                                        phi_1795_ = _e1749;
                                        if (_e1903 != 0u) {
                                            let _e1905 = vec4<f32>(_e1799.x, _e1799.y, _e1836.x, _e1836.y);
                                            let _e1906 = _e1905.xy;
                                            let _e1907 = _e1905.zw;
                                            let _e1910 = ((_e1906 - (_e1907 * 2f)) + _e1873);
                                            let _e1911 = (_e1906 - _e1907);
                                            if (abs(_e1910.x) < 0.000015258789f) {
                                                if (abs(_e1911.x) > 0.000001f) {
                                                    phi_1968_ = clamp((_e1799.x * (0.5f / _e1911.x)), -10000f, 10000f);
                                                } else {
                                                    phi_1968_ = 0.5f;
                                                }
                                                let _e1933 = phi_1968_;
                                                phi_1969_ = _e1933;
                                                phi_1970_ = _e1933;
                                            } else {
                                                let _e1915 = (1f / _e1910.x);
                                                let _e1921 = sqrt(max(((_e1911.x * _e1911.x) - (_e1910.x * _e1799.x)), 0f));
                                                phi_1969_ = ((_e1911.x + _e1921) * _e1915);
                                                phi_1970_ = ((_e1911.x - _e1921) * _e1915);
                                            }
                                            let _e1935 = phi_1969_;
                                            let _e1937 = phi_1970_;
                                            let _e1941 = (_e1911.y * 2f);
                                            let _e1950 = (vec2<f32>(((((_e1910.y * _e1937) - _e1941) * _e1937) + _e1799.y), ((((_e1910.y * _e1935) - _e1941) * _e1935) + _e1799.y)) * _e740.y);
                                            phi_1997_ = _e1747;
                                            phi_1998_ = _e1749;
                                            if ((_e1902 & 1u) != 0u) {
                                                phi_1997_ = max(_e1747, clamp((1f - (abs(_e1950.x) * 2f)), 0f, 1f));
                                                phi_1998_ = (_e1749 - clamp((_e1950.x + 0.5f), 0f, 1f));
                                            }
                                            let _e1963 = phi_1997_;
                                            let _e1965 = phi_1998_;
                                            phi_2011_ = _e1963;
                                            phi_2012_ = _e1965;
                                            if (_e1903 > 1u) {
                                                phi_2011_ = max(_e1963, clamp((1f - (abs(_e1950.y) * 2f)), 0f, 1f));
                                                phi_2012_ = (_e1965 + clamp((_e1950.y + 0.5f), 0f, 1f));
                                            }
                                            let _e1977 = phi_2011_;
                                            let _e1979 = phi_2012_;
                                            phi_1792_ = _e1977;
                                            phi_1795_ = _e1979;
                                        }
                                        let _e1981 = phi_1792_;
                                        let _e1983 = phi_1795_;
                                        local_31 = _e1981;
                                        local_32 = _e1983;
                                        continue;
                                    } else {
                                        break;
                                    }
                                    continuing {
                                        let _e2264 = local_31;
                                        phi_1791_ = _e2264;
                                        let _e2267 = local_32;
                                        phi_1794_ = _e2267;
                                        phi_1796_ = (_e1751 + 1u);
                                    }
                                }
                                let _e1986 = local_11;
                                let _e1988 = local_12;
                                let _e1991 = local_13;
                                let _e1993 = local_14;
                                let _e1998 = local_15;
                                let _e2000 = local_16;
                                let _e2005 = local_17;
                                let _e2008 = local_18;
                                phi_2025_ = clamp(max((abs(((_e1986 * _e1988) + (_e1991 * _e1993))) / max((_e1998 + _e2000), 0.000015258789f)), min(abs(_e2005), abs(_e2008))), 0f, 1f);
                                break;
                            }
                        }
                        let _e2014 = phi_2025_;
                        local_28 = (_e1453 + _e2014);
                        continue;
                    } else {
                        break;
                    }
                    continuing {
                        let _e2242 = local_28;
                        phi_1506_ = _e2242;
                        phi_1509_ = (_e1455 + 1u);
                    }
                }
                let _e2019 = local_19;
                let _e2020 = (_e2019 * select(1f, 0.25f, _e735));
                phi_2040_ = _e2020;
                if any((_e116 != vec2<f32>(1f, 0f))) {
                    phi_2040_ = (_e2020 * clamp((0.5f - max((abs(_e1439) - _e707.x), (abs(_e1443) - _e707.y))), 0f, 1f));
                }
                let _e2032 = phi_2040_;
                phi_2059_ = _e113;
                if ((_e121 & 33u) == 1u) {
                    let _e2036 = in_u002e_var_u002e_TEXCOORD0_1[0i];
                    let _e2038 = in_u002e_var_u002e_TEXCOORD1_1[0i];
                    let _e2041 = in_u002e_var_u002e_TEXCOORD5_1[0i];
                    let _e2043 = in_u002e_var_u002e_TEXCOORD5_1[1i];
                    phi_2059_ = mix(_e113, _e114, vec4(smoothstep(_e2041, max(_e2043, (_e2041 + 0.5f)), (_e2036 - _e2038))));
                }
                let _e2050 = phi_2059_;
                phi_2085_ = _e2032;
                if ((_e121 & 16u) != 0u) {
                    let _e2060 = clamp(_e2032, 0f, 1f);
                    let _e2062 = (1f - (2f * pow(clamp(dot(_e2050.xyz, vec3<f32>(0.2126f, 0.7152f, 0.0722f)), 0f, 1f), 0.45454544f)));
                    phi_2085_ = mix(_e2032, (_e2060 + ((_e2060 * (1f - _e2060)) * ((select(0.46f, 0.76f, (_e2062 >= 0f)) * _e2062) + (0.42f * (_e2060 - 0.5f))))), clamp(((36f - _e706.y) * 0.06666667f), 0f, 1f));
                }
                let _e2075 = phi_2085_;
                phi_2093_ = (vec4<f32>(_e2050.x, _e2050.y, _e2050.z, 1f) * (_e2050.w * _e2075));
            } else {
                let _e742 = ((_e710 + _e707) / _e706);
                let _e746 = vec2<f32>(_e742.x, (1f - _e742.y));
                phi_830_ = 0f;
                phi_833_ = 0u;
                loop {
                    let _e748 = phi_830_;
                    let _e750 = phi_833_;
                    local_10 = _e748;
                    if (_e750 < _e736) {
                        if _e735 {
                            let _e753 = kRgss[_e750];
                            phi_845_ = (_e746 + (_e753 * _e737));
                        } else {
                            phi_845_ = _e746;
                        }
                        let _e757 = phi_845_;
                        let _e759 = in_u002e_var_u002e_TEXCOORD8_1[0i];
                        let _e761 = in_u002e_var_u002e_TEXCOORD8_1[1i];
                        switch i32(0u) {
                            default: {
                                let _e763 = (_e761 & 65535u);
                                let _e766 = ((_e761 >> u32(16u)) & 65535u);
                                phi_859_ = true;
                                if (_e763 != 0u) {
                                    phi_859_ = (_e766 == 0u);
                                }
                                let _e770 = phi_859_;
                                if _e770 {
                                    phi_1349_ = 0f;
                                    break;
                                }
                                let _e790 = g_slug_bands.member[((_e759 + bitcast<u32>(clamp(i32((_e757.y * f32(_e763))), 0i, (bitcast<i32>(_e763) - 1i)))) * 2u)];
                                phi_884_ = 0f;
                                phi_887_ = 0f;
                                phi_889_ = 0u;
                                loop {
                                    let _e794 = phi_884_;
                                    let _e796 = phi_887_;
                                    let _e798 = phi_889_;
                                    local_2 = _e796;
                                    local_3 = _e794;
                                    local_6 = _e794;
                                    local_8 = _e796;
                                    if (_e798 < _e790.x) {
                                        let _e806 = g_slug_bands.member[(((_e759 + _e790.y) + _e798) * 2u)][0i];
                                        let _e809 = g_slug_curves.member[_e806];
                                        let _e828 = (_e809.x >> u32(16u));
                                        let _e846 = (vec2<f32>(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e809.x & 65535u)).x), ((((_e809.x & 32768u) << u32(16u)) | 2139095040u) | ((_e809.x & 1023u) << u32(13u))), ((_e809.x & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e828 & 65535u)).x), ((((_e828 & 32768u) << u32(16u)) | 2139095040u) | ((_e828 & 1023u) << u32(13u))), ((_e828 & 32767u) > 31744u)))) - _e757);
                                        let _e865 = (_e809.y >> u32(16u));
                                        let _e883 = (vec2<f32>(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e809.y & 65535u)).x), ((((_e809.y & 32768u) << u32(16u)) | 2139095040u) | ((_e809.y & 1023u) << u32(13u))), ((_e809.y & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e865 & 65535u)).x), ((((_e865 & 32768u) << u32(16u)) | 2139095040u) | ((_e865 & 1023u) << u32(13u))), ((_e865 & 32767u) > 31744u)))) - _e757);
                                        let _e902 = (_e809.z >> u32(16u));
                                        let _e920 = (vec2<f32>(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e809.z & 65535u)).x), ((((_e809.z & 32768u) << u32(16u)) | 2139095040u) | ((_e809.z & 1023u) << u32(13u))), ((_e809.z & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e902 & 65535u)).x), ((((_e902 & 32768u) << u32(16u)) | 2139095040u) | ((_e902 & 1023u) << u32(13u))), ((_e902 & 32767u) > 31744u)))) - _e757);
                                        if ((max(max(_e846.x, _e883.x), _e920.x) * _e740.x) < -0.5f) {
                                            break;
                                        }
                                        let _e949 = (11892u >> u32(((((bitcast<u32>(_e920.y) >> u32(29u)) & 4u) | ((((bitcast<u32>(_e883.y) >> u32(30u)) & 2u) | ((bitcast<u32>(_e846.y) >> u32(31u)) & 4294967293u)) & 4294967291u)) & 31u)));
                                        let _e950 = (_e949 & 257u);
                                        phi_885_ = _e794;
                                        phi_888_ = _e796;
                                        if (_e950 != 0u) {
                                            let _e952 = vec4<f32>(_e846.x, _e846.y, _e883.x, _e883.y);
                                            let _e953 = _e952.xy;
                                            let _e954 = _e952.zw;
                                            let _e957 = ((_e953 - (_e954 * 2f)) + _e920);
                                            let _e958 = (_e953 - _e954);
                                            if (abs(_e957.y) < 0.000015258789f) {
                                                if (abs(_e958.y) > 0.000001f) {
                                                    phi_1061_ = clamp((_e846.y * (0.5f / _e958.y)), -10000f, 10000f);
                                                } else {
                                                    phi_1061_ = 0.5f;
                                                }
                                                let _e980 = phi_1061_;
                                                phi_1062_ = _e980;
                                                phi_1063_ = _e980;
                                            } else {
                                                let _e962 = (1f / _e957.y);
                                                let _e968 = sqrt(max(((_e958.y * _e958.y) - (_e957.y * _e846.y)), 0f));
                                                phi_1062_ = ((_e958.y + _e968) * _e962);
                                                phi_1063_ = ((_e958.y - _e968) * _e962);
                                            }
                                            let _e982 = phi_1062_;
                                            let _e984 = phi_1063_;
                                            let _e988 = (_e958.x * 2f);
                                            let _e997 = (vec2<f32>(((((_e957.x * _e984) - _e988) * _e984) + _e846.x), ((((_e957.x * _e982) - _e988) * _e982) + _e846.x)) * _e740.x);
                                            phi_1090_ = _e794;
                                            phi_1091_ = _e796;
                                            if ((_e949 & 1u) != 0u) {
                                                phi_1090_ = max(_e794, clamp((1f - (abs(_e997.x) * 2f)), 0f, 1f));
                                                phi_1091_ = (_e796 + clamp((_e997.x + 0.5f), 0f, 1f));
                                            }
                                            let _e1010 = phi_1090_;
                                            let _e1012 = phi_1091_;
                                            phi_1104_ = _e1010;
                                            phi_1105_ = _e1012;
                                            if (_e950 > 1u) {
                                                phi_1104_ = max(_e1010, clamp((1f - (abs(_e997.y) * 2f)), 0f, 1f));
                                                phi_1105_ = (_e1012 - clamp((_e997.y + 0.5f), 0f, 1f));
                                            }
                                            let _e1024 = phi_1104_;
                                            let _e1026 = phi_1105_;
                                            phi_885_ = _e1024;
                                            phi_888_ = _e1026;
                                        }
                                        let _e1028 = phi_885_;
                                        let _e1030 = phi_888_;
                                        local_24 = _e1028;
                                        local_25 = _e1030;
                                        continue;
                                    } else {
                                        break;
                                    }
                                    continuing {
                                        let _e2189 = local_24;
                                        phi_884_ = _e2189;
                                        let _e2192 = local_25;
                                        phi_887_ = _e2192;
                                        phi_889_ = (_e798 + 1u);
                                    }
                                }
                                let _e1038 = g_slug_bands.member[(((_e759 + _e763) + bitcast<u32>(clamp(i32((_e757.x * f32(_e766))), 0i, (bitcast<i32>(_e766) - 1i)))) * 2u)];
                                phi_1115_ = 0f;
                                phi_1118_ = 0f;
                                phi_1120_ = 0u;
                                loop {
                                    let _e1042 = phi_1115_;
                                    let _e1044 = phi_1118_;
                                    let _e1046 = phi_1120_;
                                    local_4 = _e1044;
                                    local_5 = _e1042;
                                    local_7 = _e1042;
                                    local_9 = _e1044;
                                    if (_e1046 < _e1038.x) {
                                        let _e1054 = g_slug_bands.member[(((_e759 + _e1038.y) + _e1046) * 2u)][0i];
                                        let _e1057 = g_slug_curves.member[_e1054];
                                        let _e1076 = (_e1057.x >> u32(16u));
                                        let _e1094 = (vec2<f32>(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e1057.x & 65535u)).x), ((((_e1057.x & 32768u) << u32(16u)) | 2139095040u) | ((_e1057.x & 1023u) << u32(13u))), ((_e1057.x & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e1076 & 65535u)).x), ((((_e1076 & 32768u) << u32(16u)) | 2139095040u) | ((_e1076 & 1023u) << u32(13u))), ((_e1076 & 32767u) > 31744u)))) - _e757);
                                        let _e1113 = (_e1057.y >> u32(16u));
                                        let _e1131 = (vec2<f32>(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e1057.y & 65535u)).x), ((((_e1057.y & 32768u) << u32(16u)) | 2139095040u) | ((_e1057.y & 1023u) << u32(13u))), ((_e1057.y & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e1113 & 65535u)).x), ((((_e1113 & 32768u) << u32(16u)) | 2139095040u) | ((_e1113 & 1023u) << u32(13u))), ((_e1113 & 32767u) > 31744u)))) - _e757);
                                        let _e1150 = (_e1057.z >> u32(16u));
                                        let _e1168 = (vec2<f32>(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e1057.z & 65535u)).x), ((((_e1057.z & 32768u) << u32(16u)) | 2139095040u) | ((_e1057.z & 1023u) << u32(13u))), ((_e1057.z & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e1150 & 65535u)).x), ((((_e1150 & 32768u) << u32(16u)) | 2139095040u) | ((_e1150 & 1023u) << u32(13u))), ((_e1150 & 32767u) > 31744u)))) - _e757);
                                        if ((max(max(_e1094.y, _e1131.y), _e1168.y) * _e740.y) < -0.5f) {
                                            break;
                                        }
                                        let _e1197 = (11892u >> u32(((((bitcast<u32>(_e1168.x) >> u32(29u)) & 4u) | ((((bitcast<u32>(_e1131.x) >> u32(30u)) & 2u) | ((bitcast<u32>(_e1094.x) >> u32(31u)) & 4294967293u)) & 4294967291u)) & 31u)));
                                        let _e1198 = (_e1197 & 257u);
                                        phi_1116_ = _e1042;
                                        phi_1119_ = _e1044;
                                        if (_e1198 != 0u) {
                                            let _e1200 = vec4<f32>(_e1094.x, _e1094.y, _e1131.x, _e1131.y);
                                            let _e1201 = _e1200.xy;
                                            let _e1202 = _e1200.zw;
                                            let _e1205 = ((_e1201 - (_e1202 * 2f)) + _e1168);
                                            let _e1206 = (_e1201 - _e1202);
                                            if (abs(_e1205.x) < 0.000015258789f) {
                                                if (abs(_e1206.x) > 0.000001f) {
                                                    phi_1292_ = clamp((_e1094.x * (0.5f / _e1206.x)), -10000f, 10000f);
                                                } else {
                                                    phi_1292_ = 0.5f;
                                                }
                                                let _e1228 = phi_1292_;
                                                phi_1293_ = _e1228;
                                                phi_1294_ = _e1228;
                                            } else {
                                                let _e1210 = (1f / _e1205.x);
                                                let _e1216 = sqrt(max(((_e1206.x * _e1206.x) - (_e1205.x * _e1094.x)), 0f));
                                                phi_1293_ = ((_e1206.x + _e1216) * _e1210);
                                                phi_1294_ = ((_e1206.x - _e1216) * _e1210);
                                            }
                                            let _e1230 = phi_1293_;
                                            let _e1232 = phi_1294_;
                                            let _e1236 = (_e1206.y * 2f);
                                            let _e1245 = (vec2<f32>(((((_e1205.y * _e1232) - _e1236) * _e1232) + _e1094.y), ((((_e1205.y * _e1230) - _e1236) * _e1230) + _e1094.y)) * _e740.y);
                                            phi_1321_ = _e1042;
                                            phi_1322_ = _e1044;
                                            if ((_e1197 & 1u) != 0u) {
                                                phi_1321_ = max(_e1042, clamp((1f - (abs(_e1245.x) * 2f)), 0f, 1f));
                                                phi_1322_ = (_e1044 - clamp((_e1245.x + 0.5f), 0f, 1f));
                                            }
                                            let _e1258 = phi_1321_;
                                            let _e1260 = phi_1322_;
                                            phi_1335_ = _e1258;
                                            phi_1336_ = _e1260;
                                            if (_e1198 > 1u) {
                                                phi_1335_ = max(_e1258, clamp((1f - (abs(_e1245.y) * 2f)), 0f, 1f));
                                                phi_1336_ = (_e1260 + clamp((_e1245.y + 0.5f), 0f, 1f));
                                            }
                                            let _e1272 = phi_1335_;
                                            let _e1274 = phi_1336_;
                                            phi_1116_ = _e1272;
                                            phi_1119_ = _e1274;
                                        }
                                        let _e1276 = phi_1116_;
                                        let _e1278 = phi_1119_;
                                        local_26 = _e1276;
                                        local_27 = _e1278;
                                        continue;
                                    } else {
                                        break;
                                    }
                                    continuing {
                                        let _e2205 = local_26;
                                        phi_1115_ = _e2205;
                                        let _e2208 = local_27;
                                        phi_1118_ = _e2208;
                                        phi_1120_ = (_e1046 + 1u);
                                    }
                                }
                                let _e1281 = local_2;
                                let _e1283 = local_3;
                                let _e1286 = local_4;
                                let _e1288 = local_5;
                                let _e1293 = local_6;
                                let _e1295 = local_7;
                                let _e1300 = local_8;
                                let _e1303 = local_9;
                                phi_1349_ = clamp(max((abs(((_e1281 * _e1283) + (_e1286 * _e1288))) / max((_e1293 + _e1295), 0.000015258789f)), min(abs(_e1300), abs(_e1303))), 0f, 1f);
                                break;
                            }
                        }
                        let _e1309 = phi_1349_;
                        local_23 = (_e748 + _e1309);
                        continue;
                    } else {
                        break;
                    }
                    continuing {
                        let _e2183 = local_23;
                        phi_830_ = _e2183;
                        phi_833_ = (_e750 + 1u);
                    }
                }
                let _e1314 = local_10;
                if ((_e121 & 1u) != 0u) {
                    let _e1328 = _e115.xy;
                    let _e1329 = length(_e1328);
                    if (_e1329 > 0.0001f) {
                        phi_1376_ = (_e1328 / vec2(_e1329));
                    } else {
                        phi_1376_ = vec2<f32>(0f, 1f);
                    }
                    let _e1334 = phi_1376_;
                    phi_1392_ = mix(_e113, _e114, vec4(clamp((0.5f + (dot((_e742 - vec2<f32>(0.5f, 0.5f)), _e1334) / (2f * max((0.5f * (abs(_e1334.x) + abs(_e1334.y))), 0.0001f)))), 0f, 1f)));
                    phi_1393_ = true;
                } else {
                    let _e1319 = ((_e121 & 2u) != 0u);
                    phi_1367_ = _e113;
                    if _e1319 {
                        phi_1367_ = mix(_e113, _e114, vec4(clamp(length(((_e742 - vec2<f32>(0.5f, 0.5f)) * 2f)), 0f, 1f)));
                    }
                    let _e1327 = phi_1367_;
                    phi_1392_ = _e1327;
                    phi_1393_ = _e1319;
                }
                let _e1351 = phi_1392_;
                let _e1353 = phi_1393_;
                phi_1476_ = _e1351;
                if _e1353 {
                    let _e1358 = clamp(_e1351, vec4<f32>(0f, 0f, 0f, 0f), vec4<f32>(1f, 1f, 1f, 1f));
                    if (_e1358.x <= 0.0031308f) {
                        phi_1411_ = (_e1358.x * 12.92f);
                    } else {
                        phi_1411_ = ((1.055f * pow(max(_e1358.x, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e1367 = phi_1411_;
                    if (_e1358.y <= 0.0031308f) {
                        phi_1422_ = (_e1358.y * 12.92f);
                    } else {
                        phi_1422_ = ((1.055f * pow(max(_e1358.y, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e1376 = phi_1422_;
                    if (_e1358.z <= 0.0031308f) {
                        phi_1433_ = (_e1358.z * 12.92f);
                    } else {
                        phi_1433_ = ((1.055f * pow(max(_e1358.z, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e1385 = phi_1433_;
                    let _e1392 = clamp((vec4<f32>(_e1367, _e1376, _e1385, f32()).xyz + vec3(((fract((52.982918f * fract(dot(_e110, vec2<f32>(0.06711056f, 0.00583715f))))) - 0.5f) * 0.003921569f))), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                    if (_e1392.x <= 0.04045f) {
                        phi_1451_ = (_e1392.x * 0.07739938f);
                    } else {
                        phi_1451_ = pow(max(((_e1392.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e1401 = phi_1451_;
                    if (_e1392.y <= 0.04045f) {
                        phi_1462_ = (_e1392.y * 0.07739938f);
                    } else {
                        phi_1462_ = pow(max(((_e1392.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e1410 = phi_1462_;
                    if (_e1392.z <= 0.04045f) {
                        phi_1473_ = (_e1392.z * 0.07739938f);
                    } else {
                        phi_1473_ = pow(max(((_e1392.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e1419 = phi_1473_;
                    phi_1476_ = vec4<f32>(_e1401, _e1410, _e1419, _e1351.w);
                }
                let _e1423 = phi_1476_;
                phi_2093_ = (vec4<f32>(_e1423.x, _e1423.y, _e1423.z, 1f) * (_e1423.w * (_e1314 * select(1f, 0.25f, _e735))));
            }
            let _e2084 = phi_2093_;
            let _e2085 = (_e2084 * _e730);
            phi_2101_ = false;
            if ((_e121 & 2147483648u) != 0u) {
                phi_2101_ = (_e2085.w > 0.00001f);
            }
            let _e2091 = phi_2101_;
            phi_2145_ = _e2085;
            if _e2091 {
                let _e2096 = clamp((_e2085.xyz / vec3(_e2085.w)), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                if (_e2096.x <= 0.0031308f) {
                    phi_2119_ = (_e2096.x * 12.92f);
                } else {
                    phi_2119_ = ((1.055f * pow(max(_e2096.x, 0f), 0.41666666f)) - 0.055f);
                }
                let _e2105 = phi_2119_;
                if (_e2096.y <= 0.0031308f) {
                    phi_2130_ = (_e2096.y * 12.92f);
                } else {
                    phi_2130_ = ((1.055f * pow(max(_e2096.y, 0f), 0.41666666f)) - 0.055f);
                }
                let _e2114 = phi_2130_;
                if (_e2096.z <= 0.0031308f) {
                    phi_2141_ = (_e2096.z * 12.92f);
                } else {
                    phi_2141_ = ((1.055f * pow(max(_e2096.z, 0f), 0.41666666f)) - 0.055f);
                }
                let _e2123 = phi_2141_;
                let _e2125 = (vec3<f32>(_e2105, _e2114, _e2123) * _e2085.w);
                phi_2145_ = vec4<f32>(_e2125.x, _e2125.y, _e2125.z, _e2085.w);
            }
            let _e2132 = phi_2145_;
            phi_2146_ = _e2132;
            break;
        }
    }
    let _e2134 = phi_2146_;
    out_u002e_var_u002e_SV_Target0_ = _e2134;
    return;
}

@fragment
fn ps_main(@location(0) in_u002e_var_u002e_TEXCOORD0_: vec2<f32>, @location(1) @interpolate(flat) in_u002e_var_u002e_TEXCOORD1_: vec4<f32>, @location(2) @interpolate(flat) in_u002e_var_u002e_TEXCOORD2_: vec4<f32>, @location(3) @interpolate(flat) in_u002e_var_u002e_TEXCOORD3_: vec4<f32>, @location(4) @interpolate(flat) in_u002e_var_u002e_TEXCOORD4_: vec4<f32>, @location(5) @interpolate(flat) in_u002e_var_u002e_TEXCOORD5_: vec4<f32>, @location(6) @interpolate(flat) in_u002e_var_u002e_TEXCOORD6_: vec4<u32>, @location(7) @interpolate(flat) in_u002e_var_u002e_TEXCOORD7_: vec2<f32>, @location(8) @interpolate(flat) in_u002e_var_u002e_TEXCOORD8_: vec2<u32>) -> @location(0) vec4<f32> {
    in_u002e_var_u002e_TEXCOORD0_1 = in_u002e_var_u002e_TEXCOORD0_;
    in_u002e_var_u002e_TEXCOORD1_1 = in_u002e_var_u002e_TEXCOORD1_;
    in_u002e_var_u002e_TEXCOORD2_1 = in_u002e_var_u002e_TEXCOORD2_;
    in_u002e_var_u002e_TEXCOORD3_1 = in_u002e_var_u002e_TEXCOORD3_;
    in_u002e_var_u002e_TEXCOORD4_1 = in_u002e_var_u002e_TEXCOORD4_;
    in_u002e_var_u002e_TEXCOORD5_1 = in_u002e_var_u002e_TEXCOORD5_;
    in_u002e_var_u002e_TEXCOORD6_1 = in_u002e_var_u002e_TEXCOORD6_;
    in_u002e_var_u002e_TEXCOORD7_1 = in_u002e_var_u002e_TEXCOORD7_;
    in_u002e_var_u002e_TEXCOORD8_1 = in_u002e_var_u002e_TEXCOORD8_;
    ps_main_1();
    let _e19 = out_u002e_var_u002e_SV_Target0_;
    return _e19;
}
