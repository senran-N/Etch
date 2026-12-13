// HLSL source SHA-256 b84de32e75ed3a4c57d304f046e5acd89dda533ed8d1272c1a049b7319bbbed0
struct ClipShapeGpu {
    bounds: vec4<f32>,
    radii: vec4<f32>,
    meta_: vec4<u32>,
    mask_params: vec4<f32>,
}

struct type_u002e_StructuredBuffer_u002e_ClipShapeGpu {
    member: array<ClipShapeGpu>,
}

@group(2) @binding(0)
var g_mask_tex: texture_2d<f32>;
@group(2) @binding(1)
var g_mask_smp: sampler;
@group(2) @binding(2)
var<storage> g_clip_shapes: type_u002e_StructuredBuffer_u002e_ClipShapeGpu;
var<private> in_u002e_var_u002e_TEXCOORD0_1: vec2<f32>;
var<private> in_u002e_var_u002e_TEXCOORD1_1: vec4<f32>;
var<private> in_u002e_var_u002e_TEXCOORD2_1: vec4<f32>;
var<private> in_u002e_var_u002e_TEXCOORD3_1: vec4<f32>;
var<private> in_u002e_var_u002e_TEXCOORD4_1: vec4<f32>;
var<private> in_u002e_var_u002e_TEXCOORD5_1: vec4<f32>;
var<private> in_u002e_var_u002e_TEXCOORD6_1: vec4<f32>;
var<private> in_u002e_var_u002e_TEXCOORD7_1: vec4<f32>;
var<private> in_u002e_var_u002e_TEXCOORD8_1: vec4<f32>;
var<private> in_u002e_var_u002e_TEXCOORD9_1: vec4<u32>;
var<private> out_u002e_var_u002e_SV_Target0_: vec4<f32>;

fn ps_main_1() {
    var phi_204_: bool;
    var phi_220_: vec2<f32>;
    var phi_228_: f32;
    var phi_291_: vec4<f32>;
    var phi_293_: vec4<f32>;
    var phi_294_: f32;
    var phi_303_: bool;
    var phi_350_: f32;
    var phi_356_: f32;
    var phi_357_: f32;
    var phi_365_: f32;
    var phi_367_: f32;
    var phi_370_: f32;
    var phi_372_: u32;
    var phi_410_: vec2<f32>;
    var phi_418_: f32;
    var phi_481_: vec4<f32>;
    var phi_483_: vec4<f32>;
    var phi_484_: f32;
    var phi_493_: bool;
    var phi_540_: f32;
    var phi_546_: f32;
    var phi_547_: f32;
    var phi_551_: f32;
    var phi_622_: f32;
    var phi_634_: f32;
    var phi_644_: f32;
    var phi_656_: f32;
    var phi_744_: f32;
    var phi_770_: f32;
    var phi_784_: f32;
    var phi_785_: f32;
    var phi_789_: f32;
    var phi_368_: f32;
    var phi_371_: f32;
    var local: f32;
    var local_1: f32;
    var phi_818_: vec2<f32>;
    var phi_826_: f32;
    var phi_889_: vec4<f32>;
    var phi_891_: vec4<f32>;
    var phi_892_: f32;
    var phi_907_: bool;
    var phi_954_: f32;
    var phi_960_: f32;
    var phi_961_: f32;
    var local_2: bool;
    var phi_970_: bool;
    var local_3: f32;
    var phi_1017_: f32;
    var phi_1023_: f32;
    var phi_1024_: f32;
    var local_4: f32;
    var local_5: f32;
    var local_6: f32;
    var local_7: f32;
    var phi_1043_: f32;
    var phi_1066_: f32;
    var local_8: bool;
    var phi_1103_: bool;
    var local_9: f32;
    var phi_1150_: f32;
    var phi_1156_: f32;
    var phi_1157_: f32;
    var local_10: bool;
    var phi_1165_: bool;
    var local_11: f32;
    var phi_1212_: f32;
    var phi_1218_: f32;
    var phi_1219_: f32;
    var local_12: f32;
    var local_13: f32;
    var phi_1230_: vec4<f32>;
    var phi_1251_: vec2<f32>;
    var phi_1304_: vec4<f32>;
    var phi_1305_: vec4<f32>;
    var phi_1306_: vec4<f32>;
    var phi_1307_: vec4<f32>;
    var phi_1341_: vec4<f32>;
    var phi_1361_: f32;
    var phi_1372_: f32;
    var phi_1383_: f32;
    var phi_1402_: f32;
    var phi_1413_: f32;
    var phi_1424_: f32;
    var phi_1426_: vec4<f32>;
    var phi_1438_: vec2<f32>;
    var phi_1446_: f32;
    var phi_1509_: vec4<f32>;
    var phi_1511_: vec4<f32>;
    var phi_1512_: f32;
    var phi_1521_: bool;
    var phi_1568_: f32;
    var phi_1574_: f32;
    var phi_1575_: f32;
    var phi_1795_: f32;
    var phi_1796_: f32;
    var phi_1800_: vec2<f32>;
    var phi_1826_: bool;
    var phi_1845_: vec4<f32>;
    var phi_1868_: bool;
    var phi_1926_: f32;
    var phi_1944_: f32;
    var phi_1945_: f32;
    var phi_1946_: f32;
    var phi_1947_: f32;
    var phi_1967_: f32;
    var phi_1973_: f32;
    var phi_1978_: f32;
    var phi_1989_: f32;
    var phi_1993_: f32;
    var phi_1994_: f32;
    var phi_2012_: bool;
    var phi_2031_: vec4<f32>;
    var phi_2036_: vec4<f32>;
    var phi_2037_: vec4<f32>;
    var phi_2038_: vec4<f32>;
    var phi_2039_: vec4<f32>;
    var phi_2040_: vec4<f32>;
    var phi_2048_: bool;
    var phi_2066_: f32;
    var phi_2077_: f32;
    var phi_2088_: f32;
    var phi_2092_: vec4<f32>;
    var phi_2093_: vec4<f32>;
    var local_14: f32;
    var local_15: f32;
    var local_16: u32;

    let _e138 = in_u002e_var_u002e_TEXCOORD0_1;
    let _e139 = in_u002e_var_u002e_TEXCOORD1_1;
    let _e140 = in_u002e_var_u002e_TEXCOORD2_1;
    let _e141 = in_u002e_var_u002e_TEXCOORD3_1;
    let _e142 = in_u002e_var_u002e_TEXCOORD4_1;
    let _e143 = in_u002e_var_u002e_TEXCOORD5_1;
    let _e144 = in_u002e_var_u002e_TEXCOORD6_1;
    let _e145 = in_u002e_var_u002e_TEXCOORD7_1;
    switch i32(0u) {
        default: {
            let _e148 = in_u002e_var_u002e_TEXCOORD9_1[0i];
            let _e150 = in_u002e_var_u002e_TEXCOORD9_1[1i];
            let _e152 = in_u002e_var_u002e_TEXCOORD9_1[3i];
            let _e153 = bitcast<f32>(_e152);
            let _e157 = in_u002e_var_u002e_TEXCOORD9_1[2i];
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
                switch i32(0u) {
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
                        let _e188 = clamp(_e184, 0f, min(_e162.x, _e162.y));
                        let _e192 = ((abs(_e165) - _e162) + vec2(_e188));
                        if (min(_e192.x, _e192.y) <= 0f) {
                            phi_293_ = vec4<f32>(1f, 0f, 0f, 0f);
                            phi_294_ = (max(_e192.x, _e192.y) - _e188);
                            break;
                        }
                        if (_e188 == 0f) {
                            phi_293_ = vec4<f32>(1f, 0f, 0f, 0f);
                            phi_294_ = length(_e192);
                            break;
                        }
                        let _e201 = max(_e188, 1f);
                        if (_e153 < 0f) {
                            let _e205 = sqrt(length((_e192 * _e192)));
                            if (_e205 < 0.001f) {
                                phi_293_ = vec4<f32>(1f, 0f, 0f, 0f);
                                phi_294_ = (_e205 - _e188);
                                break;
                            }
                            let _e209 = (_e192 / vec2(_e205));
                            let _e211 = ((_e209 * _e209) * _e209);
                            let _e213 = inverseSqrt(dot(_e211, _e211));
                            let _e224 = (_e211 * _e213);
                            phi_293_ = vec4<f32>(_e224.x, _e224.y, (((((3f / _e201) * (((_e209.x * _e209.x) * _e209.y) * _e209.y)) * _e213) * _e213) * _e213), 0f);
                            phi_294_ = ((_e205 - _e188) * _e213);
                            break;
                        }
                        let _e230 = length(_e192);
                        phi_291_ = vec4<f32>(1f, 0f, 0f, 0f);
                        if (_e230 > 0.00001f) {
                            let _e233 = (_e192 / vec2(_e230));
                            phi_291_ = vec4<f32>(_e233.x, _e233.y, (1f / _e201), 0f);
                        }
                        let _e238 = phi_291_;
                        phi_293_ = _e238;
                        phi_294_ = (_e230 - _e188);
                        break;
                    }
                }
                let _e241 = phi_293_;
                let _e243 = phi_294_;
                switch i32(0u) {
                    default: {
                        phi_303_ = true;
                        if (_e241.z != 0f) {
                            phi_303_ = (abs(_e243) >= 0.75f);
                        }
                        let _e250 = phi_303_;
                        if _e250 {
                            phi_357_ = clamp((0.5f - _e243), 0f, 1f);
                            break;
                        }
                        let _e255 = max(_e241.x, _e241.y);
                        let _e256 = min(_e241.x, _e241.y);
                        let _e258 = (0.5f * (_e255 + _e256));
                        let _e260 = max((_e255 * _e256), 0.00000001f);
                        let _e262 = abs(_e243);
                        let _e266 = min((1f / _e255), (max((_e258 - _e262), 0f) / _e260));
                        let _e271 = (((0.5f - (_e256 * _e262)) / _e255) - (0.5f * _e266));
                        let _e281 = (_e243 + (((0.5f * _e241.z) * (((_e266 * _e266) * 0.083333336f) + (_e271 * _e271))) * clamp((_e266 * 64f), 0f, 1f)));
                        let _e284 = max((_e258 - abs(_e281)), 0f);
                        if (_e284 < _e256) {
                            phi_350_ = ((_e284 * _e284) / (2f * _e260));
                        } else {
                            phi_350_ = ((_e284 - (0.5f * _e256)) / _e255);
                        }
                        let _e293 = phi_350_;
                        if (_e281 < 0f) {
                            phi_356_ = (1f - _e293);
                        } else {
                            phi_356_ = _e293;
                        }
                        let _e297 = phi_356_;
                        phi_357_ = _e297;
                        break;
                    }
                }
                let _e299 = phi_357_;
                phi_365_ = _e299;
            } else {
                let _e301 = (abs(_e165) - _e162);
                phi_365_ = clamp((0.5f - max(_e301.x, _e301.y)), 0f, 1f);
            }
            let _e308 = phi_365_;
            phi_367_ = 1f;
            phi_370_ = _e308;
            phi_372_ = _e157;
            loop {
                let _e310 = phi_367_;
                let _e312 = phi_370_;
                let _e314 = phi_372_;
                local = _e312;
                local_1 = _e310;
                if (_e314 != 0u) {
                    let _e319 = g_clip_shapes.member[_e314].bounds;
                    let _e323 = g_clip_shapes.member[_e314].radii;
                    let _e327 = g_clip_shapes.member[_e314].meta_;
                    let _e331 = g_clip_shapes.member[_e314].mask_params;
                    let _e335 = ((_e327.y >> u32(1u)) & 7u);
                    let _e337 = ((_e327.y & 16u) != 0u);
                    if (_e335 == 0u) {
                        let _e340 = (_e319.zw * 0.5f);
                        let _e343 = ((_e138 - _e319.xy) - _e340);
                        switch i32(0u) {
                            default: {
                                if (_e343.x > 0f) {
                                    phi_410_ = _e323.zy;
                                } else {
                                    phi_410_ = _e323.wx;
                                }
                                let _e352 = phi_410_;
                                if (_e343.y > 0f) {
                                    phi_418_ = _e352.x;
                                } else {
                                    phi_418_ = _e352.y;
                                }
                                let _e358 = phi_418_;
                                let _e362 = clamp(_e358, 0f, min(_e340.x, _e340.y));
                                let _e366 = ((abs(_e343) - _e340) + vec2(_e362));
                                if (min(_e366.x, _e366.y) <= 0f) {
                                    phi_483_ = vec4<f32>(1f, 0f, 0f, 0f);
                                    phi_484_ = (max(_e366.x, _e366.y) - _e362);
                                    break;
                                }
                                if (_e362 == 0f) {
                                    phi_483_ = vec4<f32>(1f, 0f, 0f, 0f);
                                    phi_484_ = length(_e366);
                                    break;
                                }
                                let _e375 = max(_e362, 1f);
                                if ((_e327.y & 1u) != 0u) {
                                    let _e379 = sqrt(length((_e366 * _e366)));
                                    if (_e379 < 0.001f) {
                                        phi_483_ = vec4<f32>(1f, 0f, 0f, 0f);
                                        phi_484_ = (_e379 - _e362);
                                        break;
                                    }
                                    let _e383 = (_e366 / vec2(_e379));
                                    let _e385 = ((_e383 * _e383) * _e383);
                                    let _e387 = inverseSqrt(dot(_e385, _e385));
                                    let _e398 = (_e385 * _e387);
                                    phi_483_ = vec4<f32>(_e398.x, _e398.y, (((((3f / _e375) * (((_e383.x * _e383.x) * _e383.y) * _e383.y)) * _e387) * _e387) * _e387), 0f);
                                    phi_484_ = ((_e379 - _e362) * _e387);
                                    break;
                                }
                                let _e404 = length(_e366);
                                phi_481_ = vec4<f32>(1f, 0f, 0f, 0f);
                                if (_e404 > 0.00001f) {
                                    let _e407 = (_e366 / vec2(_e404));
                                    phi_481_ = vec4<f32>(_e407.x, _e407.y, (1f / _e375), 0f);
                                }
                                let _e412 = phi_481_;
                                phi_483_ = _e412;
                                phi_484_ = (_e404 - _e362);
                                break;
                            }
                        }
                        let _e415 = phi_483_;
                        let _e417 = phi_484_;
                        switch i32(0u) {
                            default: {
                                phi_493_ = true;
                                if (_e415.z != 0f) {
                                    phi_493_ = (abs(_e417) >= 0.75f);
                                }
                                let _e424 = phi_493_;
                                if _e424 {
                                    phi_547_ = clamp((0.5f - _e417), 0f, 1f);
                                    break;
                                }
                                let _e429 = max(_e415.x, _e415.y);
                                let _e430 = min(_e415.x, _e415.y);
                                let _e432 = (0.5f * (_e429 + _e430));
                                let _e434 = max((_e429 * _e430), 0.00000001f);
                                let _e436 = abs(_e417);
                                let _e440 = min((1f / _e429), (max((_e432 - _e436), 0f) / _e434));
                                let _e445 = (((0.5f - (_e430 * _e436)) / _e429) - (0.5f * _e440));
                                let _e455 = (_e417 + (((0.5f * _e415.z) * (((_e440 * _e440) * 0.083333336f) + (_e445 * _e445))) * clamp((_e440 * 64f), 0f, 1f)));
                                let _e458 = max((_e432 - abs(_e455)), 0f);
                                if (_e458 < _e430) {
                                    phi_540_ = ((_e458 * _e458) / (2f * _e434));
                                } else {
                                    phi_540_ = ((_e458 - (0.5f * _e430)) / _e429);
                                }
                                let _e467 = phi_540_;
                                if (_e455 < 0f) {
                                    phi_546_ = (1f - _e467);
                                } else {
                                    phi_546_ = _e467;
                                }
                                let _e471 = phi_546_;
                                phi_547_ = _e471;
                                break;
                            }
                        }
                        let _e473 = phi_547_;
                        phi_551_ = _e473;
                        if _e337 {
                            phi_551_ = (1f - _e473);
                        }
                        let _e476 = phi_551_;
                        let _e494 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e327.z & 65535u)).x), ((((_e327.z & 32768u) << u32(16u)) | 2139095040u) | ((_e327.z & 1023u) << u32(13u))), ((_e327.z & 32767u) > 31744u)));
                        let _e496 = (_e327.z >> u32(16u));
                        let _e512 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e496 & 65535u)).x), ((((_e496 & 32768u) << u32(16u)) | 2139095040u) | ((_e496 & 1023u) << u32(13u))), ((_e496 & 32767u) > 31744u)));
                        let _e529 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e327.w & 65535u)).x), ((((_e327.w & 32768u) << u32(16u)) | 2139095040u) | ((_e327.w & 1023u) << u32(13u))), ((_e327.w & 32767u) > 31744u)));
                        let _e531 = (_e327.w >> u32(16u));
                        let _e547 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e531 & 65535u)).x), ((((_e531 & 32768u) << u32(16u)) | 2139095040u) | ((_e531 & 1023u) << u32(13u))), ((_e531 & 32767u) > 31744u)));
                        phi_622_ = _e310;
                        if (_e494 > 0f) {
                            let _e550 = in_u002e_var_u002e_TEXCOORD0_1[1i];
                            phi_622_ = (_e310 * smoothstep(0f, _e494, (_e550 - _e319.y)));
                        }
                        let _e556 = phi_622_;
                        phi_634_ = _e556;
                        if (_e512 > 0f) {
                            let _e562 = in_u002e_var_u002e_TEXCOORD0_1[1i];
                            phi_634_ = (_e556 * smoothstep(0f, _e512, ((_e319.y + _e319.w) - _e562)));
                        }
                        let _e567 = phi_634_;
                        phi_644_ = _e567;
                        if (_e529 > 0f) {
                            let _e570 = in_u002e_var_u002e_TEXCOORD0_1[0i];
                            phi_644_ = (_e567 * smoothstep(0f, _e529, (_e570 - _e319.x)));
                        }
                        let _e576 = phi_644_;
                        phi_656_ = _e576;
                        if (_e547 > 0f) {
                            let _e582 = in_u002e_var_u002e_TEXCOORD0_1[0i];
                            phi_656_ = (_e576 * smoothstep(0f, _e547, ((_e319.x + _e319.z) - _e582)));
                        }
                        let _e587 = phi_656_;
                        phi_368_ = _e587;
                        phi_371_ = min(_e312, _e476);
                    } else {
                        let _e606 = (_e327.z >> u32(16u));
                        let _e639 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e327.w & 65535u)).x), ((((_e327.w & 32768u) << u32(16u)) | 2139095040u) | ((_e327.w & 1023u) << u32(13u))), ((_e327.w & 32767u) > 31744u)));
                        let _e641 = (_e327.w >> u32(16u));
                        let _e657 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e641 & 65535u)).x), ((((_e641 & 32768u) << u32(16u)) | 2139095040u) | ((_e641 & 1023u) << u32(13u))), ((_e641 & 32767u) > 31744u)));
                        if (_e335 == 1u) {
                            let _e665 = clamp(((dot(_e138, _e331.xy) - _e331.z) * _e331.w), 0f, 1f);
                            switch i32(0u) {
                                default: {
                                    let _e667 = (_e657 - _e639);
                                    if (abs(_e667) > 0.00001f) {
                                        let _e672 = clamp(((_e665 - _e639) / _e667), 0f, 1f);
                                        phi_744_ = ((_e672 * _e672) * (3f - (2f * _e672)));
                                        break;
                                    }
                                    phi_744_ = select(0f, 1f, (_e665 >= _e639));
                                    break;
                                }
                            }
                            let _e680 = phi_744_;
                            phi_785_ = _e680;
                        } else {
                            if (_e335 == 2u) {
                                let _e686 = length(((_e138 - _e331.xy) * _e331.zw));
                                switch i32(0u) {
                                    default: {
                                        let _e688 = (_e657 - _e639);
                                        if (abs(_e688) > 0.00001f) {
                                            let _e693 = clamp(((_e686 - _e639) / _e688), 0f, 1f);
                                            phi_770_ = ((_e693 * _e693) * (3f - (2f * _e693)));
                                            break;
                                        }
                                        phi_770_ = select(0f, 1f, (_e686 >= _e639));
                                        break;
                                    }
                                }
                                let _e701 = phi_770_;
                                phi_784_ = _e701;
                            } else {
                                let _e711 = textureSampleLevel(g_mask_tex, g_mask_smp, mix(_e331.xy, _e331.zw, clamp(((_e138 - _e319.xy) / max(_e319.zw, vec2<f32>(0.0001f, 0.0001f))), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f))), 0f);
                                phi_784_ = (1f - _e711.w);
                            }
                            let _e715 = phi_784_;
                            phi_785_ = _e715;
                        }
                        let _e717 = phi_785_;
                        phi_789_ = _e717;
                        if _e337 {
                            phi_789_ = (1f - _e717);
                        }
                        let _e720 = phi_789_;
                        phi_368_ = (_e310 * clamp(mix(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e327.z & 65535u)).x), ((((_e327.z & 32768u) << u32(16u)) | 2139095040u) | ((_e327.z & 1023u) << u32(13u))), ((_e327.z & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e606 & 65535u)).x), ((((_e606 & 32768u) << u32(16u)) | 2139095040u) | ((_e606 & 1023u) << u32(13u))), ((_e606 & 32767u) > 31744u))), _e720), 0f, 1f));
                        phi_371_ = _e312;
                    }
                    let _e725 = phi_368_;
                    let _e727 = phi_371_;
                    local_14 = _e725;
                    local_15 = _e727;
                    local_16 = _e327.x;
                    continue;
                } else {
                    break;
                }
                continuing {
                    let _e1974 = local_14;
                    phi_367_ = _e1974;
                    let _e1977 = local_15;
                    phi_370_ = _e1977;
                    let _e1980 = local_16;
                    phi_372_ = _e1980;
                }
            }
            let _e730 = local;
            let _e732 = local_1;
            let _e733 = (_e730 * _e732);
            if (_e733 <= 0f) {
                phi_2093_ = vec4<f32>(0f, 0f, 0f, 0f);
                break;
            }
            let _e736 = max(_e139.zw, vec2<f32>(0.0001f, 0.0001f));
            let _e737 = (_e736 * 0.5f);
            let _e738 = _e139.xy;
            let _e740 = (_e138 - (_e738 + _e737));
            if (_e148 == 12u) {
                switch i32(0u) {
                    default: {
                        local_6 = _e740.x;
                        if (_e740.x > 0f) {
                            phi_818_ = _e141.zy;
                        } else {
                            phi_818_ = _e141.wx;
                        }
                        let _e750 = phi_818_;
                        local_4 = _e740.y;
                        local_12 = _e740.y;
                        if (_e740.y > 0f) {
                            phi_826_ = _e750.x;
                        } else {
                            phi_826_ = _e750.y;
                        }
                        let _e756 = phi_826_;
                        let _e760 = clamp(_e756, 0f, min(_e737.x, _e737.y));
                        let _e764 = ((abs(_e740) - _e737) + vec2(_e760));
                        local_5 = _e737.y;
                        local_7 = _e737.x;
                        local_13 = _e737.y;
                        if (min(_e764.x, _e764.y) <= 0f) {
                            phi_891_ = vec4<f32>(1f, 0f, 0f, 0f);
                            phi_892_ = (max(_e764.x, _e764.y) - _e760);
                            break;
                        }
                        if (_e760 == 0f) {
                            phi_891_ = vec4<f32>(1f, 0f, 0f, 0f);
                            phi_892_ = length(_e764);
                            break;
                        }
                        let _e773 = max(_e760, 1f);
                        if ((_e150 & 32u) != 0u) {
                            let _e777 = sqrt(length((_e764 * _e764)));
                            if (_e777 < 0.001f) {
                                phi_891_ = vec4<f32>(1f, 0f, 0f, 0f);
                                phi_892_ = (_e777 - _e760);
                                break;
                            }
                            let _e781 = (_e764 / vec2(_e777));
                            let _e783 = ((_e781 * _e781) * _e781);
                            let _e785 = inverseSqrt(dot(_e783, _e783));
                            let _e796 = (_e783 * _e785);
                            phi_891_ = vec4<f32>(_e796.x, _e796.y, (((((3f / _e773) * (((_e781.x * _e781.x) * _e781.y) * _e781.y)) * _e785) * _e785) * _e785), 0f);
                            phi_892_ = ((_e777 - _e760) * _e785);
                            break;
                        }
                        let _e802 = length(_e764);
                        phi_889_ = vec4<f32>(1f, 0f, 0f, 0f);
                        if (_e802 > 0.00001f) {
                            let _e805 = (_e764 / vec2(_e802));
                            phi_889_ = vec4<f32>(_e805.x, _e805.y, (1f / _e773), 0f);
                        }
                        let _e810 = phi_889_;
                        phi_891_ = _e810;
                        phi_892_ = (_e802 - _e760);
                        break;
                    }
                }
                let _e813 = phi_891_;
                let _e815 = phi_892_;
                let _e817 = in_u002e_var_u002e_TEXCOORD7_1[2i];
                let _e819 = in_u002e_var_u002e_TEXCOORD8_1[1i];
                let _e820 = max(_e819, 0.5f);
                let _e821 = (_e815 / _e820);
                switch i32(0u) {
                    default: {
                        let _e824 = (_e813.z != 0f);
                        phi_907_ = true;
                        local_2 = _e824;
                        local_3 = _e813.z;
                        local_8 = _e824;
                        local_9 = _e813.z;
                        local_10 = _e824;
                        local_11 = _e813.z;
                        if _e824 {
                            phi_907_ = (abs(_e821) >= 0.75f);
                        }
                        let _e828 = phi_907_;
                        if _e828 {
                            phi_961_ = clamp((0.5f - _e821), 0f, 1f);
                            break;
                        }
                        let _e833 = max(_e813.x, _e813.y);
                        let _e834 = min(_e813.x, _e813.y);
                        let _e836 = (0.5f * (_e833 + _e834));
                        let _e838 = max((_e833 * _e834), 0.00000001f);
                        let _e840 = abs(_e821);
                        let _e844 = min((1f / _e833), (max((_e836 - _e840), 0f) / _e838));
                        let _e849 = (((0.5f - (_e834 * _e840)) / _e833) - (0.5f * _e844));
                        let _e859 = (_e821 + (((0.5f * _e813.z) * (((_e844 * _e844) * 0.083333336f) + (_e849 * _e849))) * clamp((_e844 * 64f), 0f, 1f)));
                        let _e862 = max((_e836 - abs(_e859)), 0f);
                        if (_e862 < _e834) {
                            phi_954_ = ((_e862 * _e862) / (2f * _e838));
                        } else {
                            phi_954_ = ((_e862 - (0.5f * _e834)) / _e833);
                        }
                        let _e871 = phi_954_;
                        if (_e859 < 0f) {
                            phi_960_ = (1f - _e871);
                        } else {
                            phi_960_ = _e871;
                        }
                        let _e875 = phi_960_;
                        phi_961_ = _e875;
                        break;
                    }
                }
                let _e877 = phi_961_;
                let _e879 = ((_e815 + _e817) / _e820);
                switch i32(0u) {
                    default: {
                        let _e882 = local_2;
                        phi_970_ = true;
                        if _e882 {
                            phi_970_ = (abs(_e879) >= 0.75f);
                        }
                        let _e886 = phi_970_;
                        if _e886 {
                            phi_1024_ = clamp((0.5f - _e879), 0f, 1f);
                            break;
                        }
                        let _e891 = max(_e813.x, _e813.y);
                        let _e892 = min(_e813.x, _e813.y);
                        let _e894 = (0.5f * (_e891 + _e892));
                        let _e896 = max((_e891 * _e892), 0.00000001f);
                        let _e898 = abs(_e879);
                        let _e902 = min((1f / _e891), (max((_e894 - _e898), 0f) / _e896));
                        let _e907 = (((0.5f - (_e892 * _e898)) / _e891) - (0.5f * _e902));
                        let _e909 = local_3;
                        let _e919 = (_e879 + (((0.5f * _e909) * (((_e902 * _e902) * 0.083333336f) + (_e907 * _e907))) * clamp((_e902 * 64f), 0f, 1f)));
                        let _e922 = max((_e894 - abs(_e919)), 0f);
                        if (_e922 < _e892) {
                            phi_1017_ = ((_e922 * _e922) / (2f * _e896));
                        } else {
                            phi_1017_ = ((_e922 - (0.5f * _e892)) / _e891);
                        }
                        let _e931 = phi_1017_;
                        if (_e919 < 0f) {
                            phi_1023_ = (1f - _e931);
                        } else {
                            phi_1023_ = _e931;
                        }
                        let _e935 = phi_1023_;
                        phi_1024_ = _e935;
                        break;
                    }
                }
                let _e937 = phi_1024_;
                let _e939 = max((_e877 - _e937), 0f);
                let _e941 = local_4;
                let _e943 = local_5;
                let _e946 = local_6;
                let _e948 = local_7;
                let _e952 = in_u002e_var_u002e_TEXCOORD7_1[0i];
                let _e953 = (atan2((_e941 / _e943), (_e946 / _e948)) - _e952);
                let _e956 = fract((_e953 * -0.15915494f));
                phi_1043_ = _e956;
                if ((_e150 & 1u) != 0u) {
                    phi_1043_ = min(_e956, fract((0.5f - (_e953 * 0.15915494f))));
                }
                let _e963 = phi_1043_;
                let _e965 = in_u002e_var_u002e_TEXCOORD7_1[1i];
                let _e969 = clamp((1f - (_e963 / max(_e965, 0.001f))), 0f, 1f);
                let _e973 = ((_e969 * _e969) * (3f - (2f * _e969)));
                let _e975 = in_u002e_var_u002e_TEXCOORD7_1[3i];
                if (_e975 > 0f) {
                    phi_1066_ = clamp((1f - (abs((_e815 + (0.5f * _e817))) / _e975)), 0f, 1f);
                } else {
                    phi_1066_ = 0f;
                }
                let _e984 = phi_1066_;
                let _e995 = in_u002e_var_u002e_TEXCOORD6_1[3i];
                let _e1005 = in_u002e_var_u002e_TEXCOORD4_1[3i];
                let _e1010 = ((vec4<f32>(_e144.x, _e144.y, _e144.z, 1f) * ((_e995 * _e939) * (1f - _e973))) + (vec4<f32>(_e142.x, _e142.y, _e142.z, 1f) * ((_e1005 * _e973) * (_e939 + ((((_e984 * _e984) * _e984) * 0.5f) * (1f - _e939))))));
                phi_1230_ = _e1010;
                if ((_e150 & 2u) != 0u) {
                    switch i32(0u) {
                        default: {
                            let _e1015 = local_8;
                            phi_1103_ = true;
                            if _e1015 {
                                phi_1103_ = (abs(_e815) >= 0.75f);
                            }
                            let _e1019 = phi_1103_;
                            if _e1019 {
                                phi_1157_ = clamp((0.5f - _e815), 0f, 1f);
                                break;
                            }
                            let _e1024 = max(_e813.x, _e813.y);
                            let _e1025 = min(_e813.x, _e813.y);
                            let _e1027 = (0.5f * (_e1024 + _e1025));
                            let _e1029 = max((_e1024 * _e1025), 0.00000001f);
                            let _e1031 = abs(_e815);
                            let _e1035 = min((1f / _e1024), (max((_e1027 - _e1031), 0f) / _e1029));
                            let _e1040 = (((0.5f - (_e1025 * _e1031)) / _e1024) - (0.5f * _e1035));
                            let _e1042 = local_9;
                            let _e1052 = (_e815 + (((0.5f * _e1042) * (((_e1035 * _e1035) * 0.083333336f) + (_e1040 * _e1040))) * clamp((_e1035 * 64f), 0f, 1f)));
                            let _e1055 = max((_e1027 - abs(_e1052)), 0f);
                            if (_e1055 < _e1025) {
                                phi_1150_ = ((_e1055 * _e1055) / (2f * _e1029));
                            } else {
                                phi_1150_ = ((_e1055 - (0.5f * _e1025)) / _e1024);
                            }
                            let _e1064 = phi_1150_;
                            if (_e1052 < 0f) {
                                phi_1156_ = (1f - _e1064);
                            } else {
                                phi_1156_ = _e1064;
                            }
                            let _e1068 = phi_1156_;
                            phi_1157_ = _e1068;
                            break;
                        }
                    }
                    let _e1070 = phi_1157_;
                    let _e1071 = (_e815 + 1f);
                    switch i32(0u) {
                        default: {
                            let _e1074 = local_10;
                            phi_1165_ = true;
                            if _e1074 {
                                phi_1165_ = (abs(_e1071) >= 0.75f);
                            }
                            let _e1078 = phi_1165_;
                            if _e1078 {
                                phi_1219_ = clamp((-0.5f - _e815), 0f, 1f);
                                break;
                            }
                            let _e1083 = max(_e813.x, _e813.y);
                            let _e1084 = min(_e813.x, _e813.y);
                            let _e1086 = (0.5f * (_e1083 + _e1084));
                            let _e1088 = max((_e1083 * _e1084), 0.00000001f);
                            let _e1090 = abs(_e1071);
                            let _e1094 = min((1f / _e1083), (max((_e1086 - _e1090), 0f) / _e1088));
                            let _e1099 = (((0.5f - (_e1084 * _e1090)) / _e1083) - (0.5f * _e1094));
                            let _e1101 = local_11;
                            let _e1111 = (_e1071 + (((0.5f * _e1101) * (((_e1094 * _e1094) * 0.083333336f) + (_e1099 * _e1099))) * clamp((_e1094 * 64f), 0f, 1f)));
                            let _e1114 = max((_e1086 - abs(_e1111)), 0f);
                            if (_e1114 < _e1084) {
                                phi_1212_ = ((_e1114 * _e1114) / (2f * _e1088));
                            } else {
                                phi_1212_ = ((_e1114 - (0.5f * _e1084)) / _e1083);
                            }
                            let _e1123 = phi_1212_;
                            if (_e1111 < 0f) {
                                phi_1218_ = (1f - _e1123);
                            } else {
                                phi_1218_ = _e1123;
                            }
                            let _e1127 = phi_1218_;
                            phi_1219_ = _e1127;
                            break;
                        }
                    }
                    let _e1129 = phi_1219_;
                    let _e1132 = in_u002e_var_u002e_TEXCOORD8_1[0i];
                    let _e1135 = local_12;
                    let _e1138 = local_13;
                    phi_1230_ = max(_e1010, vec4((((_e1070 - _e1129) * _e1132) * clamp((-(_e1135) / _e1138), 0f, 1f))));
                }
                let _e1145 = phi_1230_;
                phi_2040_ = _e1145;
            } else {
                if (_e148 == 11u) {
                    let _e1149 = clamp(((_e740 + _e737) / _e736), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f));
                    let _e1151 = in_u002e_var_u002e_TEXCOORD8_1[1i];
                    phi_1251_ = _e1149;
                    if (_e1151 != 0f) {
                        phi_1251_ = clamp((_e1149 + (sin(((_e1149.yx * 3.1415927f) + vec2(_e1151))) * 0.12f)), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f));
                    }
                    let _e1162 = phi_1251_;
                    let _e1164 = ((_e150 & 1u) != 0u);
                    phi_1304_ = _e143;
                    phi_1305_ = _e145;
                    phi_1306_ = _e144;
                    phi_1307_ = _e142;
                    if _e1164 {
                        let _e1165 = _e142.xyz;
                        let _e1171 = pow(max(vec3<f32>(dot(_e1165, vec3<f32>(0.41222146f, 0.53633255f, 0.051445995f)), dot(_e1165, vec3<f32>(0.2119035f, 0.6806995f, 0.10739696f)), dot(_e1165, vec3<f32>(0.08830246f, 0.28171885f, 0.6299787f))), vec3<f32>(0f, 0f, 0f)), vec3<f32>(0.33333334f, 0.33333334f, 0.33333334f));
                        let _e1175 = vec3<f32>(dot(_e1171, vec3<f32>(0.21045426f, 0.7936178f, -0.004072047f)), dot(_e1171, vec3<f32>(1.9779985f, -2.4285922f, 0.4505937f)), dot(_e1171, vec3<f32>(0.025904037f, 0.78277177f, -0.80867577f)));
                        let _e1181 = _e144.xyz;
                        let _e1187 = pow(max(vec3<f32>(dot(_e1181, vec3<f32>(0.41222146f, 0.53633255f, 0.051445995f)), dot(_e1181, vec3<f32>(0.2119035f, 0.6806995f, 0.10739696f)), dot(_e1181, vec3<f32>(0.08830246f, 0.28171885f, 0.6299787f))), vec3<f32>(0f, 0f, 0f)), vec3<f32>(0.33333334f, 0.33333334f, 0.33333334f));
                        let _e1191 = vec3<f32>(dot(_e1187, vec3<f32>(0.21045426f, 0.7936178f, -0.004072047f)), dot(_e1187, vec3<f32>(1.9779985f, -2.4285922f, 0.4505937f)), dot(_e1187, vec3<f32>(0.025904037f, 0.78277177f, -0.80867577f)));
                        let _e1197 = _e143.xyz;
                        let _e1203 = pow(max(vec3<f32>(dot(_e1197, vec3<f32>(0.41222146f, 0.53633255f, 0.051445995f)), dot(_e1197, vec3<f32>(0.2119035f, 0.6806995f, 0.10739696f)), dot(_e1197, vec3<f32>(0.08830246f, 0.28171885f, 0.6299787f))), vec3<f32>(0f, 0f, 0f)), vec3<f32>(0.33333334f, 0.33333334f, 0.33333334f));
                        let _e1207 = vec3<f32>(dot(_e1203, vec3<f32>(0.21045426f, 0.7936178f, -0.004072047f)), dot(_e1203, vec3<f32>(1.9779985f, -2.4285922f, 0.4505937f)), dot(_e1203, vec3<f32>(0.025904037f, 0.78277177f, -0.80867577f)));
                        let _e1213 = _e145.xyz;
                        let _e1219 = pow(max(vec3<f32>(dot(_e1213, vec3<f32>(0.41222146f, 0.53633255f, 0.051445995f)), dot(_e1213, vec3<f32>(0.2119035f, 0.6806995f, 0.10739696f)), dot(_e1213, vec3<f32>(0.08830246f, 0.28171885f, 0.6299787f))), vec3<f32>(0f, 0f, 0f)), vec3<f32>(0.33333334f, 0.33333334f, 0.33333334f));
                        let _e1223 = vec3<f32>(dot(_e1219, vec3<f32>(0.21045426f, 0.7936178f, -0.004072047f)), dot(_e1219, vec3<f32>(1.9779985f, -2.4285922f, 0.4505937f)), dot(_e1219, vec3<f32>(0.025904037f, 0.78277177f, -0.80867577f)));
                        phi_1304_ = vec4<f32>(_e1207.x, _e1207.y, _e1207.z, _e143.w);
                        phi_1305_ = vec4<f32>(_e1223.x, _e1223.y, _e1223.z, _e145.w);
                        phi_1306_ = vec4<f32>(_e1191.x, _e1191.y, _e1191.z, _e144.w);
                        phi_1307_ = vec4<f32>(_e1175.x, _e1175.y, _e1175.z, _e142.w);
                    }
                    let _e1230 = phi_1304_;
                    let _e1232 = phi_1305_;
                    let _e1234 = phi_1306_;
                    let _e1236 = phi_1307_;
                    let _e1238 = vec4(_e1162.x);
                    let _e1243 = mix(mix(_e1236, _e1234, _e1238), mix(_e1232, _e1230, _e1238), vec4(_e1162.y));
                    phi_1341_ = _e1243;
                    if _e1164 {
                        let _e1259 = vec3<f32>(((_e1243.x + (0.39633778f * _e1243.y)) + (0.21580376f * _e1243.z)), ((_e1243.x - (0.105561346f * _e1243.y)) - (0.06385417f * _e1243.z)), ((_e1243.x - (0.08948418f * _e1243.y)) - (1.2914855f * _e1243.z)));
                        let _e1261 = ((_e1259 * _e1259) * _e1259);
                        let _e1266 = clamp(vec3<f32>(dot(_e1261, vec3<f32>(4.0767417f, -3.3077116f, 0.23096994f)), dot(_e1261, vec3<f32>(-1.268438f, 2.6097574f, -0.34131938f)), dot(_e1261, vec3<f32>(-0.0041960864f, -0.7034186f, 1.7076147f))), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                        phi_1341_ = vec4<f32>(_e1266.x, _e1266.y, _e1266.z, _e1243.w);
                    }
                    let _e1273 = phi_1341_;
                    let _e1275 = in_u002e_var_u002e_TEXCOORD8_1[0i];
                    phi_1426_ = _e1273;
                    if (_e1275 > 0f) {
                        if (_e1273.x <= 0.0031308f) {
                            phi_1361_ = (_e1273.x * 12.92f);
                        } else {
                            phi_1361_ = ((1.055f * pow(max(_e1273.x, 0f), 0.41666666f)) - 0.055f);
                        }
                        let _e1289 = phi_1361_;
                        if (_e1273.y <= 0.0031308f) {
                            phi_1372_ = (_e1273.y * 12.92f);
                        } else {
                            phi_1372_ = ((1.055f * pow(max(_e1273.y, 0f), 0.41666666f)) - 0.055f);
                        }
                        let _e1298 = phi_1372_;
                        if (_e1273.z <= 0.0031308f) {
                            phi_1383_ = (_e1273.z * 12.92f);
                        } else {
                            phi_1383_ = ((1.055f * pow(max(_e1273.z, 0f), 0.41666666f)) - 0.055f);
                        }
                        let _e1307 = phi_1383_;
                        let _e1315 = clamp((vec4<f32>(_e1289, _e1298, _e1307, _e1273.w).xyz + vec3(((fract((52.982918f * fract(dot(_e138, vec2<f32>(0.06711056f, 0.00583715f))))) - 0.5f) * _e1275))), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                        if (_e1315.x <= 0.04045f) {
                            phi_1402_ = (_e1315.x * 0.07739938f);
                        } else {
                            phi_1402_ = pow(max(((_e1315.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                        }
                        let _e1324 = phi_1402_;
                        if (_e1315.y <= 0.04045f) {
                            phi_1413_ = (_e1315.y * 0.07739938f);
                        } else {
                            phi_1413_ = pow(max(((_e1315.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                        }
                        let _e1333 = phi_1413_;
                        if (_e1315.z <= 0.04045f) {
                            phi_1424_ = (_e1315.z * 0.07739938f);
                        } else {
                            phi_1424_ = pow(max(((_e1315.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                        }
                        let _e1342 = phi_1424_;
                        phi_1426_ = vec4<f32>(_e1324, _e1333, _e1342, _e1273.w);
                    }
                    let _e1345 = phi_1426_;
                    switch i32(0u) {
                        default: {
                            if (_e740.x > 0f) {
                                phi_1438_ = _e141.zy;
                            } else {
                                phi_1438_ = _e141.wx;
                            }
                            let _e1354 = phi_1438_;
                            if (_e740.y > 0f) {
                                phi_1446_ = _e1354.x;
                            } else {
                                phi_1446_ = _e1354.y;
                            }
                            let _e1360 = phi_1446_;
                            let _e1364 = clamp(_e1360, 0f, min(_e737.x, _e737.y));
                            let _e1368 = ((abs(_e740) - _e737) + vec2(_e1364));
                            if (min(_e1368.x, _e1368.y) <= 0f) {
                                phi_1511_ = vec4<f32>(1f, 0f, 0f, 0f);
                                phi_1512_ = (max(_e1368.x, _e1368.y) - _e1364);
                                break;
                            }
                            if (_e1364 == 0f) {
                                phi_1511_ = vec4<f32>(1f, 0f, 0f, 0f);
                                phi_1512_ = length(_e1368);
                                break;
                            }
                            let _e1377 = max(_e1364, 1f);
                            if ((_e150 & 32u) != 0u) {
                                let _e1381 = sqrt(length((_e1368 * _e1368)));
                                if (_e1381 < 0.001f) {
                                    phi_1511_ = vec4<f32>(1f, 0f, 0f, 0f);
                                    phi_1512_ = (_e1381 - _e1364);
                                    break;
                                }
                                let _e1385 = (_e1368 / vec2(_e1381));
                                let _e1387 = ((_e1385 * _e1385) * _e1385);
                                let _e1389 = inverseSqrt(dot(_e1387, _e1387));
                                let _e1400 = (_e1387 * _e1389);
                                phi_1511_ = vec4<f32>(_e1400.x, _e1400.y, (((((3f / _e1377) * (((_e1385.x * _e1385.x) * _e1385.y) * _e1385.y)) * _e1389) * _e1389) * _e1389), 0f);
                                phi_1512_ = ((_e1381 - _e1364) * _e1389);
                                break;
                            }
                            let _e1406 = length(_e1368);
                            phi_1509_ = vec4<f32>(1f, 0f, 0f, 0f);
                            if (_e1406 > 0.00001f) {
                                let _e1409 = (_e1368 / vec2(_e1406));
                                phi_1509_ = vec4<f32>(_e1409.x, _e1409.y, (1f / _e1377), 0f);
                            }
                            let _e1414 = phi_1509_;
                            phi_1511_ = _e1414;
                            phi_1512_ = (_e1406 - _e1364);
                            break;
                        }
                    }
                    let _e1417 = phi_1511_;
                    let _e1419 = phi_1512_;
                    switch i32(0u) {
                        default: {
                            phi_1521_ = true;
                            if (_e1417.z != 0f) {
                                phi_1521_ = (abs(_e1419) >= 0.75f);
                            }
                            let _e1426 = phi_1521_;
                            if _e1426 {
                                phi_1575_ = clamp((0.5f - _e1419), 0f, 1f);
                                break;
                            }
                            let _e1431 = max(_e1417.x, _e1417.y);
                            let _e1432 = min(_e1417.x, _e1417.y);
                            let _e1434 = (0.5f * (_e1431 + _e1432));
                            let _e1436 = max((_e1431 * _e1432), 0.00000001f);
                            let _e1438 = abs(_e1419);
                            let _e1442 = min((1f / _e1431), (max((_e1434 - _e1438), 0f) / _e1436));
                            let _e1447 = (((0.5f - (_e1432 * _e1438)) / _e1431) - (0.5f * _e1442));
                            let _e1457 = (_e1419 + (((0.5f * _e1417.z) * (((_e1442 * _e1442) * 0.083333336f) + (_e1447 * _e1447))) * clamp((_e1442 * 64f), 0f, 1f)));
                            let _e1460 = max((_e1434 - abs(_e1457)), 0f);
                            if (_e1460 < _e1432) {
                                phi_1568_ = ((_e1460 * _e1460) / (2f * _e1436));
                            } else {
                                phi_1568_ = ((_e1460 - (0.5f * _e1432)) / _e1431);
                            }
                            let _e1469 = phi_1568_;
                            if (_e1457 < 0f) {
                                phi_1574_ = (1f - _e1469);
                            } else {
                                phi_1574_ = _e1469;
                            }
                            let _e1473 = phi_1574_;
                            phi_1575_ = _e1473;
                            break;
                        }
                    }
                    let _e1475 = phi_1575_;
                    phi_2039_ = (vec4<f32>(_e1345.x, _e1345.y, _e1345.z, 1f) * (_e1345.w * _e1475));
                } else {
                    if (_e148 == 6u) {
                        let _e1484 = (_e138 - _e738);
                        let _e1486 = (_e1484 - _e145.xy);
                        let _e1488 = in_u002e_var_u002e_TEXCOORD7_1[2i];
                        let _e1489 = max(_e1488, 2f);
                        let _e1491 = in_u002e_var_u002e_TEXCOORD7_1[3i];
                        let _e1492 = max(_e1491, 4f);
                        let _e1494 = in_u002e_var_u002e_TEXCOORD8_1[2i];
                        let _e1497 = in_u002e_var_u002e_TEXCOORD8_1[3i];
                        let _e1515 = (_e1486 - (floor(((_e1486 / vec2(_e1492)) + vec2<f32>(0.5f, 0.5f))) * _e1492));
                        let _e1525 = in_u002e_var_u002e_TEXCOORD5_1[0i];
                        let _e1530 = in_u002e_var_u002e_TEXCOORD5_1[1i];
                        let _e1542 = in_u002e_var_u002e_TEXCOORD4_1[3i];
                        let _e1550 = in_u002e_var_u002e_TEXCOORD6_1[3i];
                        let _e1554 = (vec4<f32>(_e144.x, _e144.y, _e144.z, 1f) * clamp((_e1550 * max(clamp((0.85f - min(abs(_e1515.x), abs(_e1515.y))), 0f, 1f), (clamp((1.1f - min(abs((_e1484.x - _e1525)), abs((_e1484.y - _e1530)))), 0f, 1f) * 0.65f))), 0f, 1f));
                        phi_2038_ = (_e1554 + ((vec4<f32>(_e142.x, _e142.y, _e142.z, 1f) * (_e1542 * (clamp((0.5f - (length((_e1486 - (floor(((_e1486 / vec2(_e1489)) + vec2<f32>(0.5f, 0.5f))) * _e1489))) - max(_e1494, 0.5f))), 0f, 1f) * clamp(_e1497, 0f, 1f)))) * (1f - _e1554.w)));
                    } else {
                        if (_e148 == 7u) {
                            let _e1562 = (_e738 + (_e145.xy * _e736));
                            let _e1565 = (_e738 + (_e145.zw * _e736));
                            let _e1568 = (_e738 + (_e141.xy * _e736));
                            switch i32(0u) {
                                default: {
                                    let _e1570 = (_e1565 - _e1562);
                                    let _e1573 = ((_e1562 - (_e1565 * 2f)) + _e1568);
                                    let _e1574 = dot(_e1573, _e1573);
                                    if (_e1574 < 0.01f) {
                                        let _e1576 = (_e1568 - _e1562);
                                        let _e1582 = clamp((dot((_e138 - _e1562), _e1576) / max(dot(_e1576, _e1576), 0.0001f)), 0f, 1f);
                                        phi_1800_ = vec2<f32>(length((_e138 - mix(_e1562, _e1568, vec2(_e1582)))), _e1582);
                                        break;
                                    }
                                    let _e1588 = (_e1570 * 2f);
                                    let _e1589 = (_e1562 - _e138);
                                    let _e1590 = (1f / _e1574);
                                    let _e1592 = (_e1590 * dot(_e1570, _e1573));
                                    let _e1597 = (_e1590 * ((2f * dot(_e1570, _e1570)) + dot(_e1589, _e1573)));
                                    let _e1602 = ((_e1597 * 0.33333334f) - (_e1592 * _e1592));
                                    let _e1609 = ((_e1592 * (((2f * _e1592) * _e1592) - _e1597)) + (_e1590 * dot(_e1589, _e1570)));
                                    let _e1612 = ((_e1609 * _e1609) + (4f * ((_e1602 * _e1602) * _e1602)));
                                    if (_e1612 >= 0f) {
                                        let _e1614 = sqrt(_e1612);
                                        let _e1619 = ((vec2<f32>(_e1614, -(_e1614)) - vec2(_e1609)) * 0.5f);
                                        let _e1626 = (vec2<f32>(vec2<i32>(sign(_e1619))) * pow(max(abs(_e1619), vec2<f32>(0.000000000001f, 0.000000000001f)), vec2<f32>(0.33333334f, 0.33333334f)));
                                        let _e1631 = clamp(((_e1626.x + _e1626.y) - _e1592), 0f, 1f);
                                        let _e1635 = (_e1589 + ((_e1588 + (_e1573 * _e1631)) * _e1631));
                                        phi_1795_ = _e1631;
                                        phi_1796_ = dot(_e1635, _e1635);
                                    } else {
                                        let _e1639 = sqrt(max(-(_e1602), 0.00000001f));
                                        let _e1646 = (acos(clamp((_e1609 / (((-2f * _e1639) * _e1639) * _e1639)), -1f, 1f)) * 0.33333334f);
                                        let _e1647 = cos(_e1646);
                                        let _e1648 = sin(_e1646);
                                        let _e1658 = clamp(((vec4<f32>((_e1647 + _e1647), ((_e1648 * -1.7320508f) - _e1647), ((_e1648 * 1.7320508f) - _e1647), 0f) * _e1639) - vec4(_e1592)), vec4<f32>(0f, 0f, 0f, 0f), vec4<f32>(1f, 1f, 1f, 1f));
                                        let _e1663 = (_e1589 + ((_e1588 + (_e1573 * _e1658.x)) * _e1658.x));
                                        let _e1668 = (_e1589 + ((_e1588 + (_e1573 * _e1658.y)) * _e1658.y));
                                        let _e1673 = (_e1589 + ((_e1588 + (_e1573 * _e1658.z)) * _e1658.z));
                                        let _e1674 = dot(_e1663, _e1663);
                                        let _e1675 = dot(_e1668, _e1668);
                                        let _e1676 = dot(_e1673, _e1673);
                                        let _e1677 = (_e1675 < _e1674);
                                        let _e1679 = select(_e1674, _e1675, _e1677);
                                        let _e1680 = (_e1676 < _e1679);
                                        phi_1795_ = select(select(_e1658.x, _e1658.y, _e1677), _e1658.z, _e1680);
                                        phi_1796_ = select(_e1679, _e1676, _e1680);
                                    }
                                    let _e1684 = phi_1795_;
                                    let _e1686 = phi_1796_;
                                    phi_1800_ = vec2<f32>(sqrt(max(_e1686, 0f)), _e1684);
                                    break;
                                }
                            }
                            let _e1691 = phi_1800_;
                            let _e1695 = in_u002e_var_u002e_TEXCOORD8_1[2i];
                            let _e1698 = in_u002e_var_u002e_TEXCOORD8_1[3i];
                            let _e1699 = (_e1691.x - max(_e1695, 0.5f));
                            let _e1703 = mix(_e142, _e143, vec4(_e1691.y));
                            let _e1710 = (vec4<f32>(_e1703.x, _e1703.y, _e1703.z, 1f) * (_e1703.w * clamp((0.5f - _e1699), 0f, 1f)));
                            phi_1826_ = false;
                            if (_e1698 > 0.25f) {
                                let _e1713 = in_u002e_var_u002e_TEXCOORD6_1[3i];
                                phi_1826_ = (_e1713 > 0f);
                            }
                            let _e1716 = phi_1826_;
                            phi_1845_ = vec4<f32>(0f, 0f, 0f, 0f);
                            if _e1716 {
                                let _e1717 = max(_e1699, 0f);
                                let _e1730 = in_u002e_var_u002e_TEXCOORD6_1[3i];
                                phi_1845_ = (vec4<f32>(_e144.x, _e144.y, _e144.z, 1f) * (_e1730 * exp((-((_e1717 * _e1717)) / max(((0.35f * _e1698) * _e1698), 1f)))));
                            }
                            let _e1734 = phi_1845_;
                            phi_2037_ = (_e1710 + (_e1734 * (1f - _e1710.w)));
                        } else {
                            let _e1740 = in_u002e_var_u002e_TEXCOORD7_1[0i];
                            let _e1742 = in_u002e_var_u002e_TEXCOORD7_1[1i];
                            let _e1743 = abs(_e1742);
                            let _e1745 = in_u002e_var_u002e_TEXCOORD7_1[2i];
                            let _e1746 = max(_e1745, 0.5f);
                            let _e1748 = in_u002e_var_u002e_TEXCOORD7_1[3i];
                            let _e1749 = max(_e1748, 0.5f);
                            let _e1751 = in_u002e_var_u002e_TEXCOORD8_1[3i];
                            phi_1868_ = true;
                            if (_e1743 < 0.0001f) {
                                phi_1868_ = ((_e150 & 32u) != 0u);
                            }
                            let _e1756 = phi_1868_;
                            phi_2036_ = vec4<f32>(0f, 0f, 0f, 0f);
                            if _e1756 {
                                let _e1758 = (_e1740 + (0.5f * _e1742));
                                let _e1759 = cos(_e1758);
                                let _e1760 = sin(_e1758);
                                let _e1761 = vec2<f32>(_e1759, _e1760);
                                let _e1764 = dot(_e740, _e1761);
                                let _e1765 = dot(_e740, vec2<f32>(-(_e1760), _e1759));
                                let _e1766 = (_e1743 >= 6.283f);
                                if _e1766 {
                                    phi_1947_ = (abs((length(_e740) - _e1746)) - _e1749);
                                } else {
                                    if (_e1743 < 0.0001f) {
                                        phi_1946_ = (length((_e740 - (_e1761 * _e1746))) - _e1749);
                                    } else {
                                        let _e1776 = (0.5f * _e1743);
                                        let _e1777 = abs(_e1765);
                                        let _e1778 = vec2<f32>(_e1777, _e1764);
                                        let _e1779 = sin(_e1776);
                                        let _e1780 = cos(_e1776);
                                        let _e1781 = vec2<f32>(_e1779, _e1780);
                                        if ((_e1780 * _e1777) <= (_e1779 * _e1764)) {
                                            let _e1788 = (abs((length(_e1778) - _e1746)) - _e1749);
                                            phi_1926_ = _e1788;
                                            if ((_e150 & 32u) == 0u) {
                                                phi_1926_ = max(_e1788, -(length((_e1778 - (_e1781 * clamp(dot(_e1778, _e1781), max((_e1746 - _e1749), 0f), (_e1746 + _e1749)))))));
                                            }
                                            let _e1802 = phi_1926_;
                                            phi_1945_ = _e1802;
                                        } else {
                                            if ((_e150 & 32u) != 0u) {
                                                phi_1944_ = (length((_e1778 - (_e1781 * _e1746))) - _e1749);
                                            } else {
                                                phi_1944_ = length((_e1778 - (_e1781 * clamp(dot(_e1778, _e1781), max((_e1746 - _e1749), 0f), (_e1746 + _e1749)))));
                                            }
                                            let _e1818 = phi_1944_;
                                            phi_1945_ = _e1818;
                                        }
                                        let _e1820 = phi_1945_;
                                        phi_1946_ = _e1820;
                                    }
                                    let _e1822 = phi_1946_;
                                    phi_1947_ = _e1822;
                                }
                                let _e1824 = phi_1947_;
                                phi_1994_ = 0f;
                                if (_e1743 >= 0.0001f) {
                                    if _e1766 {
                                        let _e1826 = cos(_e1740);
                                        let _e1827 = sin(_e1740);
                                        if (length(_e740) > 0.0001f) {
                                            phi_1967_ = atan2(dot(_e740, vec2<f32>(-(_e1827), _e1826)), dot(_e740, vec2<f32>(_e1826, _e1827)));
                                        } else {
                                            phi_1967_ = 0f;
                                        }
                                        let _e1837 = phi_1967_;
                                        if (_e1742 >= 0f) {
                                            phi_1973_ = _e1837;
                                        } else {
                                            phi_1973_ = -(_e1837);
                                        }
                                        let _e1841 = phi_1973_;
                                        phi_1978_ = _e1841;
                                        if (_e1841 < 0f) {
                                            phi_1978_ = (_e1841 + 6.2831855f);
                                        }
                                        let _e1845 = phi_1978_;
                                        phi_1993_ = clamp((_e1845 / _e1743), 0f, 1f);
                                    } else {
                                        if ((abs(_e1764) + abs(_e1765)) > 0.0001f) {
                                            phi_1989_ = atan2(_e1765, _e1764);
                                        } else {
                                            phi_1989_ = 0f;
                                        }
                                        let _e1854 = phi_1989_;
                                        phi_1993_ = clamp((0.5f + (_e1854 / _e1742)), 0f, 1f);
                                    }
                                    let _e1859 = phi_1993_;
                                    phi_1994_ = _e1859;
                                }
                                let _e1861 = phi_1994_;
                                let _e1865 = mix(_e142, _e143, vec4(_e1861));
                                let _e1872 = (vec4<f32>(_e1865.x, _e1865.y, _e1865.z, 1f) * (_e1865.w * clamp((0.5f - _e1824), 0f, 1f)));
                                phi_2012_ = false;
                                if (_e1751 > 0.25f) {
                                    let _e1875 = in_u002e_var_u002e_TEXCOORD6_1[3i];
                                    phi_2012_ = (_e1875 > 0f);
                                }
                                let _e1878 = phi_2012_;
                                phi_2031_ = vec4<f32>(0f, 0f, 0f, 0f);
                                if _e1878 {
                                    let _e1879 = max(_e1824, 0f);
                                    let _e1892 = in_u002e_var_u002e_TEXCOORD6_1[3i];
                                    phi_2031_ = (vec4<f32>(_e144.x, _e144.y, _e144.z, 1f) * (_e1892 * exp((-((_e1879 * _e1879)) / max(((0.35f * _e1751) * _e1751), 1f)))));
                                }
                                let _e1896 = phi_2031_;
                                phi_2036_ = (_e1872 + (_e1896 * (1f - _e1872.w)));
                            }
                            let _e1902 = phi_2036_;
                            phi_2037_ = _e1902;
                        }
                        let _e1904 = phi_2037_;
                        phi_2038_ = _e1904;
                    }
                    let _e1906 = phi_2038_;
                    phi_2039_ = _e1906;
                }
                let _e1908 = phi_2039_;
                phi_2040_ = _e1908;
            }
            let _e1910 = phi_2040_;
            let _e1911 = (_e1910 * _e733);
            phi_2048_ = false;
            if ((_e150 & 2147483648u) != 0u) {
                phi_2048_ = (_e1911.w > 0.00001f);
            }
            let _e1917 = phi_2048_;
            phi_2092_ = _e1911;
            if _e1917 {
                let _e1922 = clamp((_e1911.xyz / vec3(_e1911.w)), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                if (_e1922.x <= 0.0031308f) {
                    phi_2066_ = (_e1922.x * 12.92f);
                } else {
                    phi_2066_ = ((1.055f * pow(max(_e1922.x, 0f), 0.41666666f)) - 0.055f);
                }
                let _e1931 = phi_2066_;
                if (_e1922.y <= 0.0031308f) {
                    phi_2077_ = (_e1922.y * 12.92f);
                } else {
                    phi_2077_ = ((1.055f * pow(max(_e1922.y, 0f), 0.41666666f)) - 0.055f);
                }
                let _e1940 = phi_2077_;
                if (_e1922.z <= 0.0031308f) {
                    phi_2088_ = (_e1922.z * 12.92f);
                } else {
                    phi_2088_ = ((1.055f * pow(max(_e1922.z, 0f), 0.41666666f)) - 0.055f);
                }
                let _e1949 = phi_2088_;
                let _e1951 = (vec3<f32>(_e1931, _e1940, _e1949) * _e1911.w);
                phi_2092_ = vec4<f32>(_e1951.x, _e1951.y, _e1951.z, _e1911.w);
            }
            let _e1958 = phi_2092_;
            phi_2093_ = _e1958;
            break;
        }
    }
    let _e1960 = phi_2093_;
    out_u002e_var_u002e_SV_Target0_ = _e1960;
    return;
}

@fragment
fn ps_main(@location(0) in_u002e_var_u002e_TEXCOORD0_: vec2<f32>, @location(1) @interpolate(flat) in_u002e_var_u002e_TEXCOORD1_: vec4<f32>, @location(2) @interpolate(flat) in_u002e_var_u002e_TEXCOORD2_: vec4<f32>, @location(3) @interpolate(flat) in_u002e_var_u002e_TEXCOORD3_: vec4<f32>, @location(4) @interpolate(flat) in_u002e_var_u002e_TEXCOORD4_: vec4<f32>, @location(5) @interpolate(flat) in_u002e_var_u002e_TEXCOORD5_: vec4<f32>, @location(6) @interpolate(flat) in_u002e_var_u002e_TEXCOORD6_: vec4<f32>, @location(7) @interpolate(flat) in_u002e_var_u002e_TEXCOORD7_: vec4<f32>, @location(8) @interpolate(flat) in_u002e_var_u002e_TEXCOORD8_: vec4<f32>, @location(9) @interpolate(flat) in_u002e_var_u002e_TEXCOORD9_: vec4<u32>) -> @location(0) vec4<f32> {
    in_u002e_var_u002e_TEXCOORD0_1 = in_u002e_var_u002e_TEXCOORD0_;
    in_u002e_var_u002e_TEXCOORD1_1 = in_u002e_var_u002e_TEXCOORD1_;
    in_u002e_var_u002e_TEXCOORD2_1 = in_u002e_var_u002e_TEXCOORD2_;
    in_u002e_var_u002e_TEXCOORD3_1 = in_u002e_var_u002e_TEXCOORD3_;
    in_u002e_var_u002e_TEXCOORD4_1 = in_u002e_var_u002e_TEXCOORD4_;
    in_u002e_var_u002e_TEXCOORD5_1 = in_u002e_var_u002e_TEXCOORD5_;
    in_u002e_var_u002e_TEXCOORD6_1 = in_u002e_var_u002e_TEXCOORD6_;
    in_u002e_var_u002e_TEXCOORD7_1 = in_u002e_var_u002e_TEXCOORD7_;
    in_u002e_var_u002e_TEXCOORD8_1 = in_u002e_var_u002e_TEXCOORD8_;
    in_u002e_var_u002e_TEXCOORD9_1 = in_u002e_var_u002e_TEXCOORD9_;
    ps_main_1();
    let _e21 = out_u002e_var_u002e_SV_Target0_;
    return _e21;
}
