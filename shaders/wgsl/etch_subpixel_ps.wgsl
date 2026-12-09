// HLSL source SHA-256 64368e09c46d4f5a8a1b44a34826c49011bd2053d1d4c5f0aecaaebb195e1ba7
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
    var phi_127_: bool;
    var phi_143_: vec2<f32>;
    var phi_151_: f32;
    var phi_164_: bool;
    var phi_180_: f32;
    var phi_197_: f32;
    var phi_203_: f32;
    var phi_207_: f32;
    var phi_210_: f32;
    var phi_212_: u32;
    var phi_250_: vec2<f32>;
    var phi_258_: f32;
    var phi_271_: bool;
    var phi_287_: f32;
    var phi_304_: f32;
    var phi_310_: f32;
    var phi_381_: f32;
    var phi_393_: f32;
    var phi_403_: f32;
    var phi_415_: f32;
    var phi_503_: f32;
    var phi_529_: f32;
    var phi_543_: f32;
    var phi_544_: f32;
    var phi_548_: f32;
    var phi_208_: f32;
    var phi_211_: f32;
    var local: f32;
    var local_1: f32;
    var phi_569_: f32;
    var phi_588_: f32;
    var phi_613_: vec4<f32>;
    var phi_614_: f32;
    var phi_620_: bool;
    var phi_634_: f32;
    var phi_656_: f32;
    var phi_667_: f32;
    var phi_678_: f32;
    var phi_681_: vec3<f32>;
    var phi_707_: vec4<f32>;
    var phi_713_: vec4<f32>;
    var local_2: f32;
    var local_3: f32;
    var local_4: u32;

    let _e67 = invarTEXCOORD0_1;
    let _e68 = invarTEXCOORD1_1;
    let _e69 = invarTEXCOORD2_1;
    let _e70 = invarTEXCOORD5_1;
    let _e71 = invarTEXCOORD6_1;
    switch bitcast<i32>(0u) {
        default: {
            let _e74 = invarTEXCOORD4_1[0i];
            let _e76 = invarTEXCOORD4_1[2i];
            let _e77 = bitcast<f32>(_e76);
            let _e81 = invarTEXCOORD4_1[1i];
            let _e82 = _e69.zw;
            let _e83 = _e69.xy;
            let _e86 = (max((_e82 - _e83), vec2<f32>(0f, 0f)) * 0.5f);
            let _e89 = (_e67 - ((_e83 + _e82) * 0.5f));
            phi_127_ = false;
            if ((_e74 & 4u) != 0u) {
                phi_127_ = (_e77 != 0f);
            }
            let _e92 = phi_127_;
            if _e92 {
                let _e94 = vec4(abs(_e77));
                switch bitcast<i32>(0u) {
                    default: {
                        if (_e89.x > 0f) {
                            phi_143_ = _e94.zy;
                        } else {
                            phi_143_ = _e94.wx;
                        }
                        let _e102 = phi_143_;
                        if (_e89.y > 0f) {
                            phi_151_ = _e102.x;
                        } else {
                            phi_151_ = _e102.y;
                        }
                        let _e108 = phi_151_;
                        let _e113 = max(min(_e108, min(_e86.x, _e86.y)), 0f);
                        let _e117 = ((abs(_e89) - _e86) + vec2(_e113));
                        phi_164_ = false;
                        if (_e77 < 0f) {
                            phi_164_ = (_e113 > 0f);
                        }
                        let _e120 = phi_164_;
                        if _e120 {
                            let _e121 = max(_e117, vec2<f32>(0f, 0f));
                            let _e122 = (_e121 * _e121);
                            let _e124 = sqrt(length(_e122));
                            if (_e124 > 0.0001f) {
                                phi_180_ = (length((_e122 * _e121)) / ((_e124 * _e124) * _e124));
                            } else {
                                phi_180_ = 1f;
                            }
                            let _e132 = phi_180_;
                            phi_197_ = (((min(max(_e117.x, _e117.y), 0f) + _e124) - _e113) / max(_e132, 0.0001f));
                            break;
                        }
                        phi_197_ = ((min(max(_e117.x, _e117.y), 0f) + length(max(_e117, vec2<f32>(0f, 0f)))) - _e113);
                        break;
                    }
                }
                let _e150 = phi_197_;
                phi_203_ = _e150;
            } else {
                let _e152 = (abs(_e89) - _e86);
                phi_203_ = max(_e152.x, _e152.y);
            }
            let _e157 = phi_203_;
            phi_207_ = 1f;
            phi_210_ = clamp((0.5f - _e157), 0f, 1f);
            phi_212_ = _e81;
            loop {
                let _e161 = phi_207_;
                let _e163 = phi_210_;
                let _e165 = phi_212_;
                local = _e163;
                local_1 = _e161;
                if (_e165 != 0u) {
                    let _e170 = g_clip_shapes.member[_e165].bounds;
                    let _e174 = g_clip_shapes.member[_e165].radii;
                    let _e178 = g_clip_shapes.member[_e165].meta_;
                    let _e182 = g_clip_shapes.member[_e165].mask_params;
                    let _e186 = ((_e178.y >> bitcast<u32>(1u)) & 7u);
                    let _e188 = ((_e178.y & 16u) != 0u);
                    if (_e186 == 0u) {
                        let _e191 = (_e170.zw * 0.5f);
                        let _e194 = ((_e67 - _e170.xy) - _e191);
                        switch bitcast<i32>(0u) {
                            default: {
                                if (_e194.x > 0f) {
                                    phi_250_ = _e174.zy;
                                } else {
                                    phi_250_ = _e174.wx;
                                }
                                let _e203 = phi_250_;
                                if (_e194.y > 0f) {
                                    phi_258_ = _e203.x;
                                } else {
                                    phi_258_ = _e203.y;
                                }
                                let _e209 = phi_258_;
                                let _e214 = max(min(_e209, min(_e191.x, _e191.y)), 0f);
                                let _e218 = ((abs(_e194) - _e191) + vec2(_e214));
                                phi_271_ = false;
                                if ((_e178.y & 1u) != 0u) {
                                    phi_271_ = (_e214 > 0f);
                                }
                                let _e221 = phi_271_;
                                if _e221 {
                                    let _e222 = max(_e218, vec2<f32>(0f, 0f));
                                    let _e223 = (_e222 * _e222);
                                    let _e225 = sqrt(length(_e223));
                                    if (_e225 > 0.0001f) {
                                        phi_287_ = (length((_e223 * _e222)) / ((_e225 * _e225) * _e225));
                                    } else {
                                        phi_287_ = 1f;
                                    }
                                    let _e233 = phi_287_;
                                    phi_304_ = (((min(max(_e218.x, _e218.y), 0f) + _e225) - _e214) / max(_e233, 0.0001f));
                                    break;
                                }
                                phi_304_ = ((min(max(_e218.x, _e218.y), 0f) + length(max(_e218, vec2<f32>(0f, 0f)))) - _e214);
                                break;
                            }
                        }
                        let _e251 = phi_304_;
                        let _e253 = clamp((0.5f - _e251), 0f, 1f);
                        phi_310_ = _e253;
                        if _e188 {
                            phi_310_ = (1f - _e253);
                        }
                        let _e256 = phi_310_;
                        let _e274 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e178.z & 65535u)).x), ((((_e178.z & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e178.z & 1023u) << bitcast<u32>(13u))), ((_e178.z & 32767u) > 31744u)));
                        let _e276 = (_e178.z >> bitcast<u32>(16u));
                        let _e292 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e276 & 65535u)).x), ((((_e276 & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e276 & 1023u) << bitcast<u32>(13u))), ((_e276 & 32767u) > 31744u)));
                        let _e309 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e178.w & 65535u)).x), ((((_e178.w & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e178.w & 1023u) << bitcast<u32>(13u))), ((_e178.w & 32767u) > 31744u)));
                        let _e311 = (_e178.w >> bitcast<u32>(16u));
                        let _e327 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e311 & 65535u)).x), ((((_e311 & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e311 & 1023u) << bitcast<u32>(13u))), ((_e311 & 32767u) > 31744u)));
                        phi_381_ = _e161;
                        if (_e274 > 0f) {
                            let _e330 = invarTEXCOORD0_1[1i];
                            phi_381_ = (_e161 * smoothstep(0f, _e274, (_e330 - _e170.y)));
                        }
                        let _e336 = phi_381_;
                        phi_393_ = _e336;
                        if (_e292 > 0f) {
                            let _e342 = invarTEXCOORD0_1[1i];
                            phi_393_ = (_e336 * smoothstep(0f, _e292, ((_e170.y + _e170.w) - _e342)));
                        }
                        let _e347 = phi_393_;
                        phi_403_ = _e347;
                        if (_e309 > 0f) {
                            let _e350 = invarTEXCOORD0_1[0i];
                            phi_403_ = (_e347 * smoothstep(0f, _e309, (_e350 - _e170.x)));
                        }
                        let _e356 = phi_403_;
                        phi_415_ = _e356;
                        if (_e327 > 0f) {
                            let _e362 = invarTEXCOORD0_1[0i];
                            phi_415_ = (_e356 * smoothstep(0f, _e327, ((_e170.x + _e170.z) - _e362)));
                        }
                        let _e367 = phi_415_;
                        phi_208_ = _e367;
                        phi_211_ = min(_e163, _e256);
                    } else {
                        let _e386 = (_e178.z >> bitcast<u32>(16u));
                        let _e419 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e178.w & 65535u)).x), ((((_e178.w & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e178.w & 1023u) << bitcast<u32>(13u))), ((_e178.w & 32767u) > 31744u)));
                        let _e421 = (_e178.w >> bitcast<u32>(16u));
                        let _e437 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e421 & 65535u)).x), ((((_e421 & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e421 & 1023u) << bitcast<u32>(13u))), ((_e421 & 32767u) > 31744u)));
                        if (_e186 == 1u) {
                            let _e445 = clamp(((dot(_e67, _e182.xy) - _e182.z) * _e182.w), 0f, 1f);
                            switch bitcast<i32>(0u) {
                                default: {
                                    let _e447 = (_e437 - _e419);
                                    if (abs(_e447) > 0.00001f) {
                                        let _e452 = clamp(((_e445 - _e419) / _e447), 0f, 1f);
                                        phi_503_ = ((_e452 * _e452) * (3f - (2f * _e452)));
                                        break;
                                    }
                                    phi_503_ = select(0f, 1f, (_e445 >= _e419));
                                    break;
                                }
                            }
                            let _e460 = phi_503_;
                            phi_544_ = _e460;
                        } else {
                            if (_e186 == 2u) {
                                let _e466 = length(((_e67 - _e182.xy) * _e182.zw));
                                switch bitcast<i32>(0u) {
                                    default: {
                                        let _e468 = (_e437 - _e419);
                                        if (abs(_e468) > 0.00001f) {
                                            let _e473 = clamp(((_e466 - _e419) / _e468), 0f, 1f);
                                            phi_529_ = ((_e473 * _e473) * (3f - (2f * _e473)));
                                            break;
                                        }
                                        phi_529_ = select(0f, 1f, (_e466 >= _e419));
                                        break;
                                    }
                                }
                                let _e481 = phi_529_;
                                phi_543_ = _e481;
                            } else {
                                let _e491 = textureSampleLevel(g_mask_tex, g_mask_smp, mix(_e182.xy, _e182.zw, clamp(((_e67 - _e170.xy) / max(_e170.zw, vec2<f32>(0.0001f, 0.0001f))), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f))), 0f);
                                phi_543_ = (1f - _e491.w);
                            }
                            let _e495 = phi_543_;
                            phi_544_ = _e495;
                        }
                        let _e497 = phi_544_;
                        phi_548_ = _e497;
                        if _e188 {
                            phi_548_ = (1f - _e497);
                        }
                        let _e500 = phi_548_;
                        phi_208_ = (_e161 * clamp(mix(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e178.z & 65535u)).x), ((((_e178.z & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e178.z & 1023u) << bitcast<u32>(13u))), ((_e178.z & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e386 & 65535u)).x), ((((_e386 & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e386 & 1023u) << bitcast<u32>(13u))), ((_e386 & 32767u) > 31744u))), _e500), 0f, 1f));
                        phi_211_ = _e163;
                    }
                    let _e505 = phi_208_;
                    let _e507 = phi_211_;
                    local_2 = _e505;
                    local_3 = _e507;
                    local_4 = _e178.x;
                    continue;
                } else {
                    break;
                }
                continuing {
                    let _e664 = local_2;
                    phi_207_ = _e664;
                    let _e667 = local_3;
                    phi_210_ = _e667;
                    let _e670 = local_4;
                    phi_212_ = _e670;
                }
            }
            let _e510 = local;
            let _e512 = local_1;
            let _e513 = (_e510 * _e512);
            phi_569_ = _e513;
            if ((_e74 & 32u) != 0u) {
                let _e517 = invarTEXCOORD0_1[0i];
                let _e519 = invarTEXCOORD3_1[0i];
                let _e522 = invarTEXCOORD3_1[1i];
                phi_569_ = (_e513 * clamp((0.5f + min((_e517 - _e519), (_e522 - _e517))), 0f, 1f));
            }
            let _e529 = phi_569_;
            if (_e529 <= 0f) {
                phi_713_ = vec4<f32>(0f, 0f, 0f, 0f);
                break;
            }
            let _e531 = textureSampleLevel(g_subpixel_atlas, g_subpixel_smp, _e68, 0f);
            if ((_e74 & 268435456u) != 0u) {
                if ((_e74 & 134217728u) != 0u) {
                    phi_588_ = _e531.x;
                } else {
                    phi_588_ = _e531.w;
                }
                let _e539 = phi_588_;
                let _e541 = invarTEXCOORD3_1[3i];
                phi_613_ = _e70;
                phi_614_ = _e541;
                if ((_e74 & 33u) == 1u) {
                    let _e545 = invarTEXCOORD0_1[0i];
                    let _e547 = invarTEXCOORD7_1[0i];
                    let _e550 = invarTEXCOORD7_1[1i];
                    let _e552 = invarTEXCOORD7_1[2i];
                    let _e557 = mix(_e70, _e71, vec4(smoothstep(_e550, max(_e552, (_e550 + 0.5f)), (_e545 - _e547))));
                    phi_613_ = _e557;
                    phi_614_ = pow(clamp(dot(_e557.xyz, vec3<f32>(0.2126f, 0.7152f, 0.0722f)), 0f, 1f), 0.45454544f);
                }
                let _e563 = phi_613_;
                let _e565 = phi_614_;
                phi_620_ = false;
                if ((_e74 & 16u) != 0u) {
                    phi_620_ = (_e539 > 0f);
                }
                let _e570 = phi_620_;
                phi_634_ = _e539;
                if _e570 {
                    let _e571 = (2f * _e565);
                    let _e579 = mix(_e539, pow(_e539, 0.74f), (clamp((1f - _e571), 0f, 1f) * 0.85f));
                    phi_634_ = mix(_e579, (_e579 * _e579), (clamp((_e571 - 1f), 0f, 1f) * 0.16f));
                }
                let _e583 = phi_634_;
                let _e587 = clamp(((_e583 * _e563.w) * _e529), 0f, 1f);
                if ((_e74 & 2147483648u) != 0u) {
                    let _e591 = clamp(_e563.xyz, vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                    if (_e591.x <= 0.0031308f) {
                        phi_656_ = (_e591.x * 12.92f);
                    } else {
                        phi_656_ = ((1.055f * pow(max(_e591.x, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e600 = phi_656_;
                    if (_e591.y <= 0.0031308f) {
                        phi_667_ = (_e591.y * 12.92f);
                    } else {
                        phi_667_ = ((1.055f * pow(max(_e591.y, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e609 = phi_667_;
                    if (_e591.z <= 0.0031308f) {
                        phi_678_ = (_e591.z * 12.92f);
                    } else {
                        phi_678_ = ((1.055f * pow(max(_e591.z, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e618 = phi_678_;
                    phi_681_ = vec3<f32>(_e600, _e609, _e618);
                } else {
                    phi_681_ = _e563.xyz;
                }
                let _e622 = phi_681_;
                let _e623 = (_e622 * _e587);
                phi_713_ = vec4<f32>(_e623.x, _e623.y, _e623.z, _e587);
                break;
            }
            phi_707_ = _e531;
            if ((_e74 & 16u) != 0u) {
                let _e631 = invarTEXCOORD3_1[3i];
                let _e632 = (2f * _e631);
                let _e642 = mix(_e531, (_e531 * (vec4<f32>(2f, 2f, 2f, 2f) - _e531)), vec4((clamp((1f - _e632), 0f, 1f) * 0.36f)));
                phi_707_ = mix(_e642, (_e642 * _e642), vec4((clamp((_e632 - 1f), 0f, 1f) * 0.16f)));
            }
            let _e647 = phi_707_;
            let _e649 = invarTEXCOORD3_1[2i];
            phi_713_ = clamp((_e647 * (_e649 * _e529)), vec4<f32>(0f, 0f, 0f, 0f), vec4<f32>(1f, 1f, 1f, 1f));
            break;
        }
    }
    let _e654 = phi_713_;
    outvarSV_Target0_ = _e654;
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
