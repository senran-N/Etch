// HLSL source SHA-256 b920c3e151f45cabd3543e51d6154f7c920864715b0ae42653eaadeb30320dbc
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
    var phi_165_: bool;
    var phi_181_: vec2<f32>;
    var phi_189_: f32;
    var phi_202_: bool;
    var phi_218_: f32;
    var phi_235_: f32;
    var phi_241_: f32;
    var phi_245_: f32;
    var phi_248_: f32;
    var phi_250_: u32;
    var phi_288_: vec2<f32>;
    var phi_296_: f32;
    var phi_309_: bool;
    var phi_325_: f32;
    var phi_342_: f32;
    var phi_348_: f32;
    var phi_419_: f32;
    var phi_431_: f32;
    var phi_441_: f32;
    var phi_453_: f32;
    var phi_541_: f32;
    var phi_567_: f32;
    var phi_581_: f32;
    var phi_582_: f32;
    var phi_586_: f32;
    var phi_246_: f32;
    var phi_249_: f32;
    var local: f32;
    var local_1: f32;
    var phi_596_: bool;
    var phi_611_: f32;
    var phi_701_: vec4<f32>;
    var phi_713_: vec2<f32>;
    var phi_721_: f32;
    var phi_734_: bool;
    var phi_750_: f32;
    var phi_767_: f32;
    var phi_785_: f32;
    var phi_825_: vec4<f32>;
    var phi_900_: vec4<f32>;
    var phi_933_: vec4<f32>;
    var phi_934_: vec4<f32>;
    var phi_935_: f32;
    var phi_967_: f32;
    var phi_977_: f32;
    var phi_987_: f32;
    var phi_1004_: vec4<f32>;
    var phi_1025_: f32;
    var phi_1036_: f32;
    var phi_1047_: f32;
    var phi_1052_: vec4<f32>;
    var phi_1064_: vec2<f32>;
    var phi_1072_: f32;
    var phi_1085_: bool;
    var phi_1101_: f32;
    var phi_1118_: f32;
    var phi_1136_: f32;
    var phi_1224_: vec4<f32>;
    var phi_1291_: vec4<f32>;
    var phi_1308_: vec2<f32>;
    var phi_1316_: f32;
    var phi_1329_: bool;
    var phi_1345_: f32;
    var phi_1362_: f32;
    var phi_1373_: vec4<f32>;
    var phi_1374_: vec4<f32>;
    var phi_1375_: vec4<f32>;
    var phi_1383_: bool;
    var phi_1401_: f32;
    var phi_1412_: f32;
    var phi_1423_: f32;
    var phi_1427_: vec4<f32>;
    var phi_1428_: vec4<f32>;
    var local_2: f32;
    var local_3: f32;
    var local_4: u32;

    let _e97 = invarTEXCOORD0_1;
    let _e98 = invarTEXCOORD1_1;
    let _e99 = invarTEXCOORD2_1;
    let _e100 = invarTEXCOORD3_1;
    let _e101 = invarTEXCOORD4_1;
    let _e102 = invarTEXCOORD5_1;
    let _e103 = invarTEXCOORD6_1;
    switch bitcast<i32>(0u) {
        default: {
            let _e106 = invarTEXCOORD8_1[0i];
            let _e108 = invarTEXCOORD8_1[1i];
            let _e110 = invarTEXCOORD8_1[2i];
            let _e112 = invarTEXCOORD8_1[3i];
            let _e113 = bitcast<f32>(_e112);
            let _e117 = invarTEXCOORD9_1[0i];
            let _e118 = _e99.zw;
            let _e119 = _e99.xy;
            let _e122 = (max((_e118 - _e119), vec2<f32>(0f, 0f)) * 0.5f);
            let _e125 = (_e97 - ((_e119 + _e118) * 0.5f));
            phi_165_ = false;
            if ((_e108 & 4u) != 0u) {
                phi_165_ = (_e113 != 0f);
            }
            let _e128 = phi_165_;
            if _e128 {
                let _e130 = vec4(abs(_e113));
                switch bitcast<i32>(0u) {
                    default: {
                        if (_e125.x > 0f) {
                            phi_181_ = _e130.zy;
                        } else {
                            phi_181_ = _e130.wx;
                        }
                        let _e138 = phi_181_;
                        if (_e125.y > 0f) {
                            phi_189_ = _e138.x;
                        } else {
                            phi_189_ = _e138.y;
                        }
                        let _e144 = phi_189_;
                        let _e149 = max(min(_e144, min(_e122.x, _e122.y)), 0f);
                        let _e153 = ((abs(_e125) - _e122) + vec2(_e149));
                        phi_202_ = false;
                        if (_e113 < 0f) {
                            phi_202_ = (_e149 > 0f);
                        }
                        let _e156 = phi_202_;
                        if _e156 {
                            let _e157 = max(_e153, vec2<f32>(0f, 0f));
                            let _e158 = (_e157 * _e157);
                            let _e160 = sqrt(length(_e158));
                            if (_e160 > 0.0001f) {
                                phi_218_ = (length((_e158 * _e157)) / ((_e160 * _e160) * _e160));
                            } else {
                                phi_218_ = 1f;
                            }
                            let _e168 = phi_218_;
                            phi_235_ = (((min(max(_e153.x, _e153.y), 0f) + _e160) - _e149) / max(_e168, 0.0001f));
                            break;
                        }
                        phi_235_ = ((min(max(_e153.x, _e153.y), 0f) + length(max(_e153, vec2<f32>(0f, 0f)))) - _e149);
                        break;
                    }
                }
                let _e186 = phi_235_;
                phi_241_ = _e186;
            } else {
                let _e188 = (abs(_e125) - _e122);
                phi_241_ = max(_e188.x, _e188.y);
            }
            let _e193 = phi_241_;
            phi_245_ = 1f;
            phi_248_ = clamp((0.5f - _e193), 0f, 1f);
            phi_250_ = _e117;
            loop {
                let _e197 = phi_245_;
                let _e199 = phi_248_;
                let _e201 = phi_250_;
                local = _e199;
                local_1 = _e197;
                if (_e201 != 0u) {
                    let _e206 = g_clip_shapes.member[_e201].bounds;
                    let _e210 = g_clip_shapes.member[_e201].radii;
                    let _e214 = g_clip_shapes.member[_e201].meta_;
                    let _e218 = g_clip_shapes.member[_e201].mask_params;
                    let _e222 = ((_e214.y >> bitcast<u32>(1u)) & 7u);
                    let _e224 = ((_e214.y & 16u) != 0u);
                    if (_e222 == 0u) {
                        let _e227 = (_e206.zw * 0.5f);
                        let _e230 = ((_e97 - _e206.xy) - _e227);
                        switch bitcast<i32>(0u) {
                            default: {
                                if (_e230.x > 0f) {
                                    phi_288_ = _e210.zy;
                                } else {
                                    phi_288_ = _e210.wx;
                                }
                                let _e239 = phi_288_;
                                if (_e230.y > 0f) {
                                    phi_296_ = _e239.x;
                                } else {
                                    phi_296_ = _e239.y;
                                }
                                let _e245 = phi_296_;
                                let _e250 = max(min(_e245, min(_e227.x, _e227.y)), 0f);
                                let _e254 = ((abs(_e230) - _e227) + vec2(_e250));
                                phi_309_ = false;
                                if ((_e214.y & 1u) != 0u) {
                                    phi_309_ = (_e250 > 0f);
                                }
                                let _e257 = phi_309_;
                                if _e257 {
                                    let _e258 = max(_e254, vec2<f32>(0f, 0f));
                                    let _e259 = (_e258 * _e258);
                                    let _e261 = sqrt(length(_e259));
                                    if (_e261 > 0.0001f) {
                                        phi_325_ = (length((_e259 * _e258)) / ((_e261 * _e261) * _e261));
                                    } else {
                                        phi_325_ = 1f;
                                    }
                                    let _e269 = phi_325_;
                                    phi_342_ = (((min(max(_e254.x, _e254.y), 0f) + _e261) - _e250) / max(_e269, 0.0001f));
                                    break;
                                }
                                phi_342_ = ((min(max(_e254.x, _e254.y), 0f) + length(max(_e254, vec2<f32>(0f, 0f)))) - _e250);
                                break;
                            }
                        }
                        let _e287 = phi_342_;
                        let _e289 = clamp((0.5f - _e287), 0f, 1f);
                        phi_348_ = _e289;
                        if _e224 {
                            phi_348_ = (1f - _e289);
                        }
                        let _e292 = phi_348_;
                        let _e310 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e214.z & 65535u)).x), ((((_e214.z & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e214.z & 1023u) << bitcast<u32>(13u))), ((_e214.z & 32767u) > 31744u)));
                        let _e312 = (_e214.z >> bitcast<u32>(16u));
                        let _e328 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e312 & 65535u)).x), ((((_e312 & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e312 & 1023u) << bitcast<u32>(13u))), ((_e312 & 32767u) > 31744u)));
                        let _e345 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e214.w & 65535u)).x), ((((_e214.w & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e214.w & 1023u) << bitcast<u32>(13u))), ((_e214.w & 32767u) > 31744u)));
                        let _e347 = (_e214.w >> bitcast<u32>(16u));
                        let _e363 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e347 & 65535u)).x), ((((_e347 & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e347 & 1023u) << bitcast<u32>(13u))), ((_e347 & 32767u) > 31744u)));
                        phi_419_ = _e197;
                        if (_e310 > 0f) {
                            let _e366 = invarTEXCOORD0_1[1i];
                            phi_419_ = (_e197 * smoothstep(0f, _e310, (_e366 - _e206.y)));
                        }
                        let _e372 = phi_419_;
                        phi_431_ = _e372;
                        if (_e328 > 0f) {
                            let _e378 = invarTEXCOORD0_1[1i];
                            phi_431_ = (_e372 * smoothstep(0f, _e328, ((_e206.y + _e206.w) - _e378)));
                        }
                        let _e383 = phi_431_;
                        phi_441_ = _e383;
                        if (_e345 > 0f) {
                            let _e386 = invarTEXCOORD0_1[0i];
                            phi_441_ = (_e383 * smoothstep(0f, _e345, (_e386 - _e206.x)));
                        }
                        let _e392 = phi_441_;
                        phi_453_ = _e392;
                        if (_e363 > 0f) {
                            let _e398 = invarTEXCOORD0_1[0i];
                            phi_453_ = (_e392 * smoothstep(0f, _e363, ((_e206.x + _e206.z) - _e398)));
                        }
                        let _e403 = phi_453_;
                        phi_246_ = _e403;
                        phi_249_ = min(_e199, _e292);
                    } else {
                        let _e422 = (_e214.z >> bitcast<u32>(16u));
                        let _e455 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e214.w & 65535u)).x), ((((_e214.w & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e214.w & 1023u) << bitcast<u32>(13u))), ((_e214.w & 32767u) > 31744u)));
                        let _e457 = (_e214.w >> bitcast<u32>(16u));
                        let _e473 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e457 & 65535u)).x), ((((_e457 & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e457 & 1023u) << bitcast<u32>(13u))), ((_e457 & 32767u) > 31744u)));
                        if (_e222 == 1u) {
                            let _e481 = clamp(((dot(_e97, _e218.xy) - _e218.z) * _e218.w), 0f, 1f);
                            switch bitcast<i32>(0u) {
                                default: {
                                    let _e483 = (_e473 - _e455);
                                    if (abs(_e483) > 0.00001f) {
                                        let _e488 = clamp(((_e481 - _e455) / _e483), 0f, 1f);
                                        phi_541_ = ((_e488 * _e488) * (3f - (2f * _e488)));
                                        break;
                                    }
                                    phi_541_ = select(0f, 1f, (_e481 >= _e455));
                                    break;
                                }
                            }
                            let _e496 = phi_541_;
                            phi_582_ = _e496;
                        } else {
                            if (_e222 == 2u) {
                                let _e502 = length(((_e97 - _e218.xy) * _e218.zw));
                                switch bitcast<i32>(0u) {
                                    default: {
                                        let _e504 = (_e473 - _e455);
                                        if (abs(_e504) > 0.00001f) {
                                            let _e509 = clamp(((_e502 - _e455) / _e504), 0f, 1f);
                                            phi_567_ = ((_e509 * _e509) * (3f - (2f * _e509)));
                                            break;
                                        }
                                        phi_567_ = select(0f, 1f, (_e502 >= _e455));
                                        break;
                                    }
                                }
                                let _e517 = phi_567_;
                                phi_581_ = _e517;
                            } else {
                                let _e527 = textureSampleLevel(g_mask_tex, g_mask_smp, mix(_e218.xy, _e218.zw, clamp(((_e97 - _e206.xy) / max(_e206.zw, vec2<f32>(0.0001f, 0.0001f))), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f))), 0f);
                                phi_581_ = (1f - _e527.w);
                            }
                            let _e531 = phi_581_;
                            phi_582_ = _e531;
                        }
                        let _e533 = phi_582_;
                        phi_586_ = _e533;
                        if _e224 {
                            phi_586_ = (1f - _e533);
                        }
                        let _e536 = phi_586_;
                        phi_246_ = (_e197 * clamp(mix(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e214.z & 65535u)).x), ((((_e214.z & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e214.z & 1023u) << bitcast<u32>(13u))), ((_e214.z & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e422 & 65535u)).x), ((((_e422 & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e422 & 1023u) << bitcast<u32>(13u))), ((_e422 & 32767u) > 31744u))), _e536), 0f, 1f));
                        phi_249_ = _e199;
                    }
                    let _e541 = phi_246_;
                    let _e543 = phi_249_;
                    local_2 = _e541;
                    local_3 = _e543;
                    local_4 = _e214.x;
                    continue;
                } else {
                    break;
                }
                continuing {
                    let _e1179 = local_2;
                    phi_245_ = _e1179;
                    let _e1182 = local_3;
                    phi_248_ = _e1182;
                    let _e1185 = local_4;
                    phi_250_ = _e1185;
                }
            }
            let _e546 = local;
            let _e548 = local_1;
            let _e549 = (_e546 * _e548);
            let _e550 = (_e106 == 3u);
            phi_596_ = false;
            if _e550 {
                phi_596_ = ((_e108 & 32u) != 0u);
            }
            let _e554 = phi_596_;
            phi_611_ = _e549;
            if _e554 {
                let _e556 = invarTEXCOORD0_1[0i];
                let _e558 = invarTEXCOORD7_1[0i];
                let _e561 = invarTEXCOORD7_1[1i];
                phi_611_ = (_e549 * clamp((0.5f + min((_e556 - _e558), (_e561 - _e556))), 0f, 1f));
            }
            let _e568 = phi_611_;
            if (_e568 <= 0f) {
                phi_1428_ = vec4<f32>(0f, 0f, 0f, 0f);
                break;
            }
            let _e571 = max(_e98.zw, vec2<f32>(0.0001f, 0.0001f));
            let _e572 = (_e571 * 0.5f);
            let _e573 = _e98.xy;
            let _e575 = (_e97 - (_e573 + _e572));
            if _e550 {
                let _e579 = _e103.xy;
                let _e580 = _e103.zw;
                let _e581 = mix(_e579, _e580, clamp(((_e97 - _e573) / _e571), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f)));
                let _e582 = (_e580 - _e579);
                let _e586 = vec2<f32>((_e582.x / _e571.x), 0f);
                let _e590 = vec2<f32>(0f, (_e582.y / _e571.y));
                switch bitcast<i32>(0u) {
                    default: {
                        if (_e110 == 1u) {
                            let _e593 = textureSampleGrad(g_tex1_, g_smp1_, _e581, _e586, _e590);
                            phi_701_ = _e593;
                            break;
                        }
                        if (_e110 == 2u) {
                            let _e595 = textureSampleGrad(g_tex2_, g_smp2_, _e581, _e586, _e590);
                            phi_701_ = _e595;
                            break;
                        }
                        if (_e110 == 3u) {
                            let _e597 = textureSampleGrad(g_tex3_, g_smp3_, _e581, _e586, _e590);
                            phi_701_ = _e597;
                            break;
                        }
                        if (_e110 == 4u) {
                            let _e599 = textureSampleGrad(g_tex4_, g_smp4_, _e581, _e586, _e590);
                            phi_701_ = _e599;
                            break;
                        }
                        if (_e110 == 5u) {
                            let _e601 = textureSampleGrad(g_tex5_, g_smp5_, _e581, _e586, _e590);
                            phi_701_ = _e601;
                            break;
                        }
                        if (_e110 == 6u) {
                            let _e603 = textureSampleGrad(g_tex6_, g_smp6_, _e581, _e586, _e590);
                            phi_701_ = _e603;
                            break;
                        }
                        if (_e110 == 7u) {
                            let _e605 = textureSampleGrad(g_tex7_, g_smp7_, _e581, _e586, _e590);
                            phi_701_ = _e605;
                            break;
                        }
                        if (_e110 == 8u) {
                            let _e607 = textureSampleGrad(g_tex8_, g_smp8_, _e581, _e586, _e590);
                            phi_701_ = _e607;
                            break;
                        }
                        let _e608 = textureSampleLevel(g_tex0_, g_smp0_, _e581, 0f);
                        phi_701_ = _e608;
                        break;
                    }
                }
                let _e610 = phi_701_;
                switch bitcast<i32>(0u) {
                    default: {
                        if (_e575.x > 0f) {
                            phi_713_ = _e100.zy;
                        } else {
                            phi_713_ = _e100.wx;
                        }
                        let _e619 = phi_713_;
                        if (_e575.y > 0f) {
                            phi_721_ = _e619.x;
                        } else {
                            phi_721_ = _e619.y;
                        }
                        let _e625 = phi_721_;
                        let _e630 = max(min(_e625, min(_e572.x, _e572.y)), 0f);
                        let _e634 = ((abs(_e575) - _e572) + vec2(_e630));
                        phi_734_ = false;
                        if ((_e108 & 1u) != 0u) {
                            phi_734_ = (_e630 > 0f);
                        }
                        let _e637 = phi_734_;
                        if _e637 {
                            let _e638 = max(_e634, vec2<f32>(0f, 0f));
                            let _e639 = (_e638 * _e638);
                            let _e641 = sqrt(length(_e639));
                            if (_e641 > 0.0001f) {
                                phi_750_ = (length((_e639 * _e638)) / ((_e641 * _e641) * _e641));
                            } else {
                                phi_750_ = 1f;
                            }
                            let _e649 = phi_750_;
                            phi_767_ = (((min(max(_e634.x, _e634.y), 0f) + _e641) - _e630) / max(_e649, 0.0001f));
                            break;
                        }
                        phi_767_ = ((min(max(_e634.x, _e634.y), 0f) + length(max(_e634, vec2<f32>(0f, 0f)))) - _e630);
                        break;
                    }
                }
                let _e667 = phi_767_;
                let _e669 = invarTEXCOORD7_1[2i];
                let _e671 = invarTEXCOORD7_1[3i];
                let _e673 = (1f / max(_e671, 0.5f));
                let _e676 = clamp((0.5f - (_e667 * _e673)), 0f, 1f);
                if (_e669 > 0f) {
                    phi_785_ = clamp((0.5f - ((_e667 + _e669) * _e673)), 0f, 1f);
                } else {
                    phi_785_ = _e676;
                }
                let _e683 = phi_785_;
                let _e685 = max((_e676 - _e683), 0f);
                let _e691 = invarTEXCOORD5_1[3i];
                if ((_e108 & 8u) != 0u) {
                    let _e700 = invarTEXCOORD4_1[3i];
                    let _e701 = ((_e610.xyz * _e101.xyz) * _e700);
                    phi_825_ = vec4<f32>(_e701.x, _e701.y, _e701.z, (_e610.w * _e700));
                } else {
                    let _e710 = invarTEXCOORD4_1[3i];
                    let _e711 = (_e610.w * _e710);
                    let _e715 = ((_e610.xyz * _e101.xyz) * _e711);
                    phi_825_ = vec4<f32>(_e715.x, _e715.y, _e715.z, _e711);
                }
                let _e721 = phi_825_;
                phi_1375_ = ((vec4<f32>(_e102.x, _e102.y, _e102.z, 1f) * (_e691 * _e685)) + (_e721 * (_e683 + (_e685 * (1f - _e691)))));
            } else {
                if (_e106 == 5u) {
                    let _e730 = clamp((_e97 * _e103.xy), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f));
                    switch bitcast<i32>(0u) {
                        default: {
                            if (_e110 == 1u) {
                                let _e733 = textureSampleLevel(g_tex1_, g_smp1_, _e730, 0f);
                                phi_900_ = _e733;
                                break;
                            }
                            if (_e110 == 2u) {
                                let _e735 = textureSampleLevel(g_tex2_, g_smp2_, _e730, 0f);
                                phi_900_ = _e735;
                                break;
                            }
                            if (_e110 == 3u) {
                                let _e737 = textureSampleLevel(g_tex3_, g_smp3_, _e730, 0f);
                                phi_900_ = _e737;
                                break;
                            }
                            if (_e110 == 4u) {
                                let _e739 = textureSampleLevel(g_tex4_, g_smp4_, _e730, 0f);
                                phi_900_ = _e739;
                                break;
                            }
                            if (_e110 == 5u) {
                                let _e741 = textureSampleLevel(g_tex5_, g_smp5_, _e730, 0f);
                                phi_900_ = _e741;
                                break;
                            }
                            if (_e110 == 6u) {
                                let _e743 = textureSampleLevel(g_tex6_, g_smp6_, _e730, 0f);
                                phi_900_ = _e743;
                                break;
                            }
                            if (_e110 == 7u) {
                                let _e745 = textureSampleLevel(g_tex7_, g_smp7_, _e730, 0f);
                                phi_900_ = _e745;
                                break;
                            }
                            if (_e110 == 8u) {
                                let _e747 = textureSampleLevel(g_tex8_, g_smp8_, _e730, 0f);
                                phi_900_ = _e747;
                                break;
                            }
                            let _e748 = textureSampleLevel(g_tex0_, g_smp0_, _e730, 0f);
                            phi_900_ = _e748;
                            break;
                        }
                    }
                    let _e750 = phi_900_;
                    let _e752 = invarTEXCOORD9_1[1i];
                    phi_934_ = _e750;
                    phi_935_ = 0f;
                    if ((_e752 >> bitcast<u32>(24u)) != 0u) {
                        phi_933_ = _e750;
                        if (_e750.w > 0.0001f) {
                            let _e773 = (_e750.xyz / vec3(_e750.w));
                            let _e780 = (max((mix(vec3(dot(_e773, vec3<f32>(0.2126f, 0.7152f, 0.0722f))), _e773, vec3((f32((_e752 & 255u)) * 0.009803922f))) * (f32(((_e752 >> bitcast<u32>(8u)) & 255u)) * 0.007843138f)), vec3<f32>(0f, 0f, 0f)) * _e750.w);
                            phi_933_ = vec4<f32>(_e780.x, _e780.y, _e780.z, _e750.w);
                        }
                        let _e787 = phi_933_;
                        phi_934_ = _e787;
                        phi_935_ = (f32(((_e752 >> bitcast<u32>(16u)) & 255u)) * 0.00039215686f);
                    }
                    let _e789 = phi_934_;
                    let _e791 = phi_935_;
                    let _e794 = invarTEXCOORD4_1[3i];
                    let _e795 = (_e101.xyz * _e794);
                    let _e802 = (vec4<f32>(_e795.x, _e795.y, _e795.z, _e794) + (_e789 * (1f - _e794)));
                    phi_1052_ = _e802;
                    if (_e802.w > 0.0001f) {
                        let _e808 = clamp((_e802.xyz / vec3(_e802.w)), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                        if (_e808.x <= 0.0031308f) {
                            phi_967_ = (_e808.x * 12.92f);
                        } else {
                            phi_967_ = ((1.055f * pow(max(_e808.x, 0f), 0.41666666f)) - 0.055f);
                        }
                        let _e819 = phi_967_;
                        if (_e808.y <= 0.0031308f) {
                            phi_977_ = (_e808.y * 12.92f);
                        } else {
                            phi_977_ = ((1.055f * pow(max(_e808.y, 0f), 0.41666666f)) - 0.055f);
                        }
                        let _e827 = phi_977_;
                        if (_e808.z <= 0.0031308f) {
                            phi_987_ = (_e808.z * 12.92f);
                        } else {
                            phi_987_ = ((1.055f * pow(max(_e808.z, 0f), 0.41666666f)) - 0.055f);
                        }
                        let _e835 = phi_987_;
                        let _e836 = vec4<f32>(_e819, _e827, _e835, 1f);
                        phi_1004_ = _e836;
                        if (_e791 > 0f) {
                            let _e848 = clamp((_e836.xyz + vec3(((fract((52.982918f * fract(dot((_e97 + vec2<f32>(17f, 31f)), vec2<f32>(0.06711056f, 0.00583715f))))) - 0.5f) * _e791))), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                            phi_1004_ = vec4<f32>(_e848.x, _e848.y, _e848.z, _e836.w);
                        }
                        let _e855 = phi_1004_;
                        let _e865 = clamp((_e855.xyz + vec3(((fract((52.982918f * fract(dot(_e97, vec2<f32>(0.06711056f, 0.00583715f))))) - 0.5f) * 0.003921569f))), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                        if (_e865.x <= 0.04045f) {
                            phi_1025_ = (_e865.x * 0.07739938f);
                        } else {
                            phi_1025_ = pow(max(((_e865.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                        }
                        let _e874 = phi_1025_;
                        if (_e865.y <= 0.04045f) {
                            phi_1036_ = (_e865.y * 0.07739938f);
                        } else {
                            phi_1036_ = pow(max(((_e865.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                        }
                        let _e883 = phi_1036_;
                        if (_e865.z <= 0.04045f) {
                            phi_1047_ = (_e865.z * 0.07739938f);
                        } else {
                            phi_1047_ = pow(max(((_e865.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                        }
                        let _e892 = phi_1047_;
                        let _e895 = (vec4<f32>(_e874, _e883, _e892, f32()).xyz * _e802.w);
                        phi_1052_ = vec4<f32>(_e895.x, _e895.y, _e895.z, _e802.w);
                    }
                    let _e902 = phi_1052_;
                    switch bitcast<i32>(0u) {
                        default: {
                            if (_e575.x > 0f) {
                                phi_1064_ = _e100.zy;
                            } else {
                                phi_1064_ = _e100.wx;
                            }
                            let _e911 = phi_1064_;
                            if (_e575.y > 0f) {
                                phi_1072_ = _e911.x;
                            } else {
                                phi_1072_ = _e911.y;
                            }
                            let _e917 = phi_1072_;
                            let _e922 = max(min(_e917, min(_e572.x, _e572.y)), 0f);
                            let _e926 = ((abs(_e575) - _e572) + vec2(_e922));
                            phi_1085_ = false;
                            if ((_e108 & 32u) != 0u) {
                                phi_1085_ = (_e922 > 0f);
                            }
                            let _e929 = phi_1085_;
                            if _e929 {
                                let _e930 = max(_e926, vec2<f32>(0f, 0f));
                                let _e931 = (_e930 * _e930);
                                let _e933 = sqrt(length(_e931));
                                if (_e933 > 0.0001f) {
                                    phi_1101_ = (length((_e931 * _e930)) / ((_e933 * _e933) * _e933));
                                } else {
                                    phi_1101_ = 1f;
                                }
                                let _e941 = phi_1101_;
                                phi_1118_ = (((min(max(_e926.x, _e926.y), 0f) + _e933) - _e922) / max(_e941, 0.0001f));
                                break;
                            }
                            phi_1118_ = ((min(max(_e926.x, _e926.y), 0f) + length(max(_e926, vec2<f32>(0f, 0f)))) - _e922);
                            break;
                        }
                    }
                    let _e959 = phi_1118_;
                    let _e961 = invarTEXCOORD7_1[2i];
                    let _e963 = invarTEXCOORD7_1[3i];
                    let _e965 = (1f / max(_e963, 0.5f));
                    let _e968 = clamp((0.5f - (_e959 * _e965)), 0f, 1f);
                    if (_e961 > 0f) {
                        phi_1136_ = clamp((0.5f - ((_e959 + _e961) * _e965)), 0f, 1f);
                    } else {
                        phi_1136_ = _e968;
                    }
                    let _e975 = phi_1136_;
                    let _e977 = max((_e968 - _e975), 0f);
                    let _e983 = invarTEXCOORD5_1[3i];
                    let _e987 = invarTEXCOORD6_1[2i];
                    phi_1374_ = ((vec4<f32>(_e102.x, _e102.y, _e102.z, 1f) * (_e983 * _e977)) + ((_e902 * _e987) * (_e975 + (_e977 * (1f - _e983)))));
                } else {
                    if (_e106 == 14u) {
                        let _e997 = clamp((_e97 * _e103.xy), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f));
                        switch bitcast<i32>(0u) {
                            default: {
                                if (_e110 == 1u) {
                                    let _e1000 = textureSampleLevel(g_tex1_, g_smp1_, _e997, 0f);
                                    phi_1224_ = _e1000;
                                    break;
                                }
                                if (_e110 == 2u) {
                                    let _e1002 = textureSampleLevel(g_tex2_, g_smp2_, _e997, 0f);
                                    phi_1224_ = _e1002;
                                    break;
                                }
                                if (_e110 == 3u) {
                                    let _e1004 = textureSampleLevel(g_tex3_, g_smp3_, _e997, 0f);
                                    phi_1224_ = _e1004;
                                    break;
                                }
                                if (_e110 == 4u) {
                                    let _e1006 = textureSampleLevel(g_tex4_, g_smp4_, _e997, 0f);
                                    phi_1224_ = _e1006;
                                    break;
                                }
                                if (_e110 == 5u) {
                                    let _e1008 = textureSampleLevel(g_tex5_, g_smp5_, _e997, 0f);
                                    phi_1224_ = _e1008;
                                    break;
                                }
                                if (_e110 == 6u) {
                                    let _e1010 = textureSampleLevel(g_tex6_, g_smp6_, _e997, 0f);
                                    phi_1224_ = _e1010;
                                    break;
                                }
                                if (_e110 == 7u) {
                                    let _e1012 = textureSampleLevel(g_tex7_, g_smp7_, _e997, 0f);
                                    phi_1224_ = _e1012;
                                    break;
                                }
                                if (_e110 == 8u) {
                                    let _e1014 = textureSampleLevel(g_tex8_, g_smp8_, _e997, 0f);
                                    phi_1224_ = _e1014;
                                    break;
                                }
                                let _e1015 = textureSampleLevel(g_tex0_, g_smp0_, _e997, 0f);
                                phi_1224_ = _e1015;
                                break;
                            }
                        }
                        let _e1017 = phi_1224_;
                        let _e1019 = invarTEXCOORD6_1[3i];
                        let _e1021 = u32((_e1019 + 0.5f));
                        switch bitcast<i32>(0u) {
                            default: {
                                if (_e1021 == 1u) {
                                    let _e1024 = textureSampleLevel(g_tex1_, g_smp1_, _e997, 0f);
                                    phi_1291_ = _e1024;
                                    break;
                                }
                                if (_e1021 == 2u) {
                                    let _e1026 = textureSampleLevel(g_tex2_, g_smp2_, _e997, 0f);
                                    phi_1291_ = _e1026;
                                    break;
                                }
                                if (_e1021 == 3u) {
                                    let _e1028 = textureSampleLevel(g_tex3_, g_smp3_, _e997, 0f);
                                    phi_1291_ = _e1028;
                                    break;
                                }
                                if (_e1021 == 4u) {
                                    let _e1030 = textureSampleLevel(g_tex4_, g_smp4_, _e997, 0f);
                                    phi_1291_ = _e1030;
                                    break;
                                }
                                if (_e1021 == 5u) {
                                    let _e1032 = textureSampleLevel(g_tex5_, g_smp5_, _e997, 0f);
                                    phi_1291_ = _e1032;
                                    break;
                                }
                                if (_e1021 == 6u) {
                                    let _e1034 = textureSampleLevel(g_tex6_, g_smp6_, _e997, 0f);
                                    phi_1291_ = _e1034;
                                    break;
                                }
                                if (_e1021 == 7u) {
                                    let _e1036 = textureSampleLevel(g_tex7_, g_smp7_, _e997, 0f);
                                    phi_1291_ = _e1036;
                                    break;
                                }
                                if (_e1021 == 8u) {
                                    let _e1038 = textureSampleLevel(g_tex8_, g_smp8_, _e997, 0f);
                                    phi_1291_ = _e1038;
                                    break;
                                }
                                let _e1039 = textureSampleLevel(g_tex0_, g_smp0_, _e997, 0f);
                                phi_1291_ = _e1039;
                                break;
                            }
                        }
                        let _e1041 = phi_1291_;
                        let _e1043 = invarTEXCOORD6_1[2i];
                        phi_1373_ = mix(_e1017, _e1041, vec4(clamp(_e1043, 0f, 1f)));
                    } else {
                        switch bitcast<i32>(0u) {
                            default: {
                                if (_e575.x > 0f) {
                                    phi_1308_ = _e100.zy;
                                } else {
                                    phi_1308_ = _e100.wx;
                                }
                                let _e1055 = phi_1308_;
                                if (_e575.y > 0f) {
                                    phi_1316_ = _e1055.x;
                                } else {
                                    phi_1316_ = _e1055.y;
                                }
                                let _e1061 = phi_1316_;
                                let _e1066 = max(min(_e1061, min(_e572.x, _e572.y)), 0f);
                                let _e1070 = ((abs(_e575) - _e572) + vec2(_e1066));
                                phi_1329_ = false;
                                if ((_e108 & 32u) != 0u) {
                                    phi_1329_ = (_e1066 > 0f);
                                }
                                let _e1073 = phi_1329_;
                                if _e1073 {
                                    let _e1074 = max(_e1070, vec2<f32>(0f, 0f));
                                    let _e1075 = (_e1074 * _e1074);
                                    let _e1077 = sqrt(length(_e1075));
                                    if (_e1077 > 0.0001f) {
                                        phi_1345_ = (length((_e1075 * _e1074)) / ((_e1077 * _e1077) * _e1077));
                                    } else {
                                        phi_1345_ = 1f;
                                    }
                                    let _e1085 = phi_1345_;
                                    phi_1362_ = (((min(max(_e1070.x, _e1070.y), 0f) + _e1077) - _e1066) / max(_e1085, 0.0001f));
                                    break;
                                }
                                phi_1362_ = ((min(max(_e1070.x, _e1070.y), 0f) + length(max(_e1070, vec2<f32>(0f, 0f)))) - _e1066);
                                break;
                            }
                        }
                        let _e1103 = phi_1362_;
                        let _e1105 = invarTEXCOORD7_1[3i];
                        let _e1111 = invarTEXCOORD4_1[3i];
                        phi_1373_ = vec4<f32>(0f, 0f, 0f, (clamp((0.5f - (_e1103 / max(_e1105, 0.5f))), 0f, 1f) * _e1111));
                    }
                    let _e1115 = phi_1373_;
                    phi_1374_ = _e1115;
                }
                let _e1117 = phi_1374_;
                phi_1375_ = _e1117;
            }
            let _e1119 = phi_1375_;
            let _e1120 = (_e1119 * _e568);
            phi_1383_ = false;
            if ((_e108 & 2147483648u) != 0u) {
                phi_1383_ = (_e1120.w > 0.00001f);
            }
            let _e1126 = phi_1383_;
            phi_1427_ = _e1120;
            if _e1126 {
                let _e1131 = clamp((_e1120.xyz / vec3(_e1120.w)), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                if (_e1131.x <= 0.0031308f) {
                    phi_1401_ = (_e1131.x * 12.92f);
                } else {
                    phi_1401_ = ((1.055f * pow(max(_e1131.x, 0f), 0.41666666f)) - 0.055f);
                }
                let _e1140 = phi_1401_;
                if (_e1131.y <= 0.0031308f) {
                    phi_1412_ = (_e1131.y * 12.92f);
                } else {
                    phi_1412_ = ((1.055f * pow(max(_e1131.y, 0f), 0.41666666f)) - 0.055f);
                }
                let _e1149 = phi_1412_;
                if (_e1131.z <= 0.0031308f) {
                    phi_1423_ = (_e1131.z * 12.92f);
                } else {
                    phi_1423_ = ((1.055f * pow(max(_e1131.z, 0f), 0.41666666f)) - 0.055f);
                }
                let _e1158 = phi_1423_;
                let _e1160 = (vec3<f32>(_e1140, _e1149, _e1158) * _e1120.w);
                phi_1427_ = vec4<f32>(_e1160.x, _e1160.y, _e1160.z, _e1120.w);
            }
            let _e1167 = phi_1427_;
            phi_1428_ = _e1167;
            break;
        }
    }
    let _e1169 = phi_1428_;
    outvarSV_Target0_ = _e1169;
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
