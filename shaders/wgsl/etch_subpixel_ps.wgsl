// HLSL source SHA-256 79489f8d572e0de2bc46835f1a60b1f07ffa925f958a38bbafdd9f63fd7e42ef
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
var g_subpixel_atlas: texture_2d<f32>;
@group(2) @binding(1)
var g_subpixel_smp: sampler;
@group(2) @binding(2)
var g_mask_tex: texture_2d<f32>;
@group(2) @binding(3)
var g_mask_smp: sampler;
@group(2) @binding(4)
var<storage> g_clip_shapes: type_u002e_StructuredBuffer_u002e_ClipShapeGpu;
var<private> in_u002e_var_u002e_TEXCOORD0_1: vec2<f32>;
var<private> in_u002e_var_u002e_TEXCOORD1_1: vec2<f32>;
var<private> in_u002e_var_u002e_TEXCOORD2_1: vec4<f32>;
var<private> in_u002e_var_u002e_TEXCOORD3_1: vec4<f32>;
var<private> in_u002e_var_u002e_TEXCOORD4_1: vec4<u32>;
var<private> in_u002e_var_u002e_TEXCOORD5_1: vec4<f32>;
var<private> in_u002e_var_u002e_TEXCOORD6_1: vec4<f32>;
var<private> in_u002e_var_u002e_TEXCOORD7_1: vec4<f32>;
var<private> out_u002e_var_u002e_SV_Target0_: vec4<f32>;

fn ps_main_1() {
    var phi_135_: bool;
    var phi_151_: vec2<f32>;
    var phi_159_: f32;
    var phi_222_: vec4<f32>;
    var phi_224_: vec4<f32>;
    var phi_225_: f32;
    var phi_234_: bool;
    var phi_281_: f32;
    var phi_287_: f32;
    var phi_288_: f32;
    var phi_296_: f32;
    var phi_298_: f32;
    var phi_301_: f32;
    var phi_303_: u32;
    var phi_341_: vec2<f32>;
    var phi_349_: f32;
    var phi_412_: vec4<f32>;
    var phi_414_: vec4<f32>;
    var phi_415_: f32;
    var phi_424_: bool;
    var phi_471_: f32;
    var phi_477_: f32;
    var phi_478_: f32;
    var phi_482_: f32;
    var phi_553_: f32;
    var phi_565_: f32;
    var phi_575_: f32;
    var phi_587_: f32;
    var phi_675_: f32;
    var phi_701_: f32;
    var phi_715_: f32;
    var phi_716_: f32;
    var phi_720_: f32;
    var phi_299_: f32;
    var phi_302_: f32;
    var local: f32;
    var local_1: f32;
    var phi_741_: f32;
    var phi_760_: f32;
    var phi_785_: vec4<f32>;
    var phi_786_: f32;
    var phi_792_: bool;
    var phi_808_: f32;
    var phi_830_: f32;
    var phi_841_: f32;
    var phi_852_: f32;
    var phi_855_: vec3<f32>;
    var phi_881_: vec4<f32>;
    var phi_887_: vec4<f32>;
    var local_2: f32;
    var local_3: f32;
    var local_4: u32;

    let _e75 = in_u002e_var_u002e_TEXCOORD0_1;
    let _e76 = in_u002e_var_u002e_TEXCOORD1_1;
    let _e77 = in_u002e_var_u002e_TEXCOORD2_1;
    let _e78 = in_u002e_var_u002e_TEXCOORD5_1;
    let _e79 = in_u002e_var_u002e_TEXCOORD6_1;
    switch i32(0u) {
        default: {
            let _e82 = in_u002e_var_u002e_TEXCOORD4_1[0i];
            let _e84 = in_u002e_var_u002e_TEXCOORD4_1[2i];
            let _e85 = bitcast<f32>(_e84);
            let _e89 = in_u002e_var_u002e_TEXCOORD4_1[1i];
            let _e90 = _e77.zw;
            let _e91 = _e77.xy;
            let _e94 = (max((_e90 - _e91), vec2<f32>(0f, 0f)) * 0.5f);
            let _e97 = (_e75 - ((_e91 + _e90) * 0.5f));
            phi_135_ = false;
            if ((_e82 & 4u) != 0u) {
                phi_135_ = (_e85 != 0f);
            }
            let _e100 = phi_135_;
            if _e100 {
                let _e102 = vec4(abs(_e85));
                switch i32(0u) {
                    default: {
                        if (_e97.x > 0f) {
                            phi_151_ = _e102.zy;
                        } else {
                            phi_151_ = _e102.wx;
                        }
                        let _e110 = phi_151_;
                        if (_e97.y > 0f) {
                            phi_159_ = _e110.x;
                        } else {
                            phi_159_ = _e110.y;
                        }
                        let _e116 = phi_159_;
                        let _e120 = clamp(_e116, 0f, min(_e94.x, _e94.y));
                        let _e124 = ((abs(_e97) - _e94) + vec2(_e120));
                        if (min(_e124.x, _e124.y) <= 0f) {
                            phi_224_ = vec4<f32>(1f, 0f, 0f, 0f);
                            phi_225_ = (max(_e124.x, _e124.y) - _e120);
                            break;
                        }
                        if (_e120 == 0f) {
                            phi_224_ = vec4<f32>(1f, 0f, 0f, 0f);
                            phi_225_ = length(_e124);
                            break;
                        }
                        let _e133 = max(_e120, 1f);
                        if (_e85 < 0f) {
                            let _e137 = sqrt(length((_e124 * _e124)));
                            if (_e137 < 0.001f) {
                                phi_224_ = vec4<f32>(1f, 0f, 0f, 0f);
                                phi_225_ = (_e137 - _e120);
                                break;
                            }
                            let _e141 = (_e124 / vec2(_e137));
                            let _e143 = ((_e141 * _e141) * _e141);
                            let _e145 = inverseSqrt(dot(_e143, _e143));
                            let _e156 = (_e143 * _e145);
                            phi_224_ = vec4<f32>(_e156.x, _e156.y, (((((3f / _e133) * (((_e141.x * _e141.x) * _e141.y) * _e141.y)) * _e145) * _e145) * _e145), 0f);
                            phi_225_ = ((_e137 - _e120) * _e145);
                            break;
                        }
                        let _e162 = length(_e124);
                        phi_222_ = vec4<f32>(1f, 0f, 0f, 0f);
                        if (_e162 > 0.00001f) {
                            let _e165 = (_e124 / vec2(_e162));
                            phi_222_ = vec4<f32>(_e165.x, _e165.y, (1f / _e133), 0f);
                        }
                        let _e170 = phi_222_;
                        phi_224_ = _e170;
                        phi_225_ = (_e162 - _e120);
                        break;
                    }
                }
                let _e173 = phi_224_;
                let _e175 = phi_225_;
                switch i32(0u) {
                    default: {
                        phi_234_ = true;
                        if (_e173.z != 0f) {
                            phi_234_ = (abs(_e175) >= 0.75f);
                        }
                        let _e182 = phi_234_;
                        if _e182 {
                            phi_288_ = clamp((0.5f - _e175), 0f, 1f);
                            break;
                        }
                        let _e187 = max(_e173.x, _e173.y);
                        let _e188 = min(_e173.x, _e173.y);
                        let _e190 = (0.5f * (_e187 + _e188));
                        let _e192 = max((_e187 * _e188), 0.00000001f);
                        let _e194 = abs(_e175);
                        let _e198 = min((1f / _e187), (max((_e190 - _e194), 0f) / _e192));
                        let _e203 = (((0.5f - (_e188 * _e194)) / _e187) - (0.5f * _e198));
                        let _e213 = (_e175 + (((0.5f * _e173.z) * (((_e198 * _e198) * 0.083333336f) + (_e203 * _e203))) * clamp((_e198 * 64f), 0f, 1f)));
                        let _e216 = max((_e190 - abs(_e213)), 0f);
                        if (_e216 < _e188) {
                            phi_281_ = ((_e216 * _e216) / (2f * _e192));
                        } else {
                            phi_281_ = ((_e216 - (0.5f * _e188)) / _e187);
                        }
                        let _e225 = phi_281_;
                        if (_e213 < 0f) {
                            phi_287_ = (1f - _e225);
                        } else {
                            phi_287_ = _e225;
                        }
                        let _e229 = phi_287_;
                        phi_288_ = _e229;
                        break;
                    }
                }
                let _e231 = phi_288_;
                phi_296_ = _e231;
            } else {
                let _e233 = (abs(_e97) - _e94);
                phi_296_ = clamp((0.5f - max(_e233.x, _e233.y)), 0f, 1f);
            }
            let _e240 = phi_296_;
            phi_298_ = 1f;
            phi_301_ = _e240;
            phi_303_ = _e89;
            loop {
                let _e242 = phi_298_;
                let _e244 = phi_301_;
                let _e246 = phi_303_;
                local = _e244;
                local_1 = _e242;
                if (_e246 != 0u) {
                    let _e251 = g_clip_shapes.member[_e246].bounds;
                    let _e255 = g_clip_shapes.member[_e246].radii;
                    let _e259 = g_clip_shapes.member[_e246].meta_;
                    let _e263 = g_clip_shapes.member[_e246].mask_params;
                    let _e267 = ((_e259.y >> u32(1u)) & 7u);
                    let _e269 = ((_e259.y & 16u) != 0u);
                    if (_e267 == 0u) {
                        let _e272 = (_e251.zw * 0.5f);
                        let _e275 = ((_e75 - _e251.xy) - _e272);
                        switch i32(0u) {
                            default: {
                                if (_e275.x > 0f) {
                                    phi_341_ = _e255.zy;
                                } else {
                                    phi_341_ = _e255.wx;
                                }
                                let _e284 = phi_341_;
                                if (_e275.y > 0f) {
                                    phi_349_ = _e284.x;
                                } else {
                                    phi_349_ = _e284.y;
                                }
                                let _e290 = phi_349_;
                                let _e294 = clamp(_e290, 0f, min(_e272.x, _e272.y));
                                let _e298 = ((abs(_e275) - _e272) + vec2(_e294));
                                if (min(_e298.x, _e298.y) <= 0f) {
                                    phi_414_ = vec4<f32>(1f, 0f, 0f, 0f);
                                    phi_415_ = (max(_e298.x, _e298.y) - _e294);
                                    break;
                                }
                                if (_e294 == 0f) {
                                    phi_414_ = vec4<f32>(1f, 0f, 0f, 0f);
                                    phi_415_ = length(_e298);
                                    break;
                                }
                                let _e307 = max(_e294, 1f);
                                if ((_e259.y & 1u) != 0u) {
                                    let _e311 = sqrt(length((_e298 * _e298)));
                                    if (_e311 < 0.001f) {
                                        phi_414_ = vec4<f32>(1f, 0f, 0f, 0f);
                                        phi_415_ = (_e311 - _e294);
                                        break;
                                    }
                                    let _e315 = (_e298 / vec2(_e311));
                                    let _e317 = ((_e315 * _e315) * _e315);
                                    let _e319 = inverseSqrt(dot(_e317, _e317));
                                    let _e330 = (_e317 * _e319);
                                    phi_414_ = vec4<f32>(_e330.x, _e330.y, (((((3f / _e307) * (((_e315.x * _e315.x) * _e315.y) * _e315.y)) * _e319) * _e319) * _e319), 0f);
                                    phi_415_ = ((_e311 - _e294) * _e319);
                                    break;
                                }
                                let _e336 = length(_e298);
                                phi_412_ = vec4<f32>(1f, 0f, 0f, 0f);
                                if (_e336 > 0.00001f) {
                                    let _e339 = (_e298 / vec2(_e336));
                                    phi_412_ = vec4<f32>(_e339.x, _e339.y, (1f / _e307), 0f);
                                }
                                let _e344 = phi_412_;
                                phi_414_ = _e344;
                                phi_415_ = (_e336 - _e294);
                                break;
                            }
                        }
                        let _e347 = phi_414_;
                        let _e349 = phi_415_;
                        switch i32(0u) {
                            default: {
                                phi_424_ = true;
                                if (_e347.z != 0f) {
                                    phi_424_ = (abs(_e349) >= 0.75f);
                                }
                                let _e356 = phi_424_;
                                if _e356 {
                                    phi_478_ = clamp((0.5f - _e349), 0f, 1f);
                                    break;
                                }
                                let _e361 = max(_e347.x, _e347.y);
                                let _e362 = min(_e347.x, _e347.y);
                                let _e364 = (0.5f * (_e361 + _e362));
                                let _e366 = max((_e361 * _e362), 0.00000001f);
                                let _e368 = abs(_e349);
                                let _e372 = min((1f / _e361), (max((_e364 - _e368), 0f) / _e366));
                                let _e377 = (((0.5f - (_e362 * _e368)) / _e361) - (0.5f * _e372));
                                let _e387 = (_e349 + (((0.5f * _e347.z) * (((_e372 * _e372) * 0.083333336f) + (_e377 * _e377))) * clamp((_e372 * 64f), 0f, 1f)));
                                let _e390 = max((_e364 - abs(_e387)), 0f);
                                if (_e390 < _e362) {
                                    phi_471_ = ((_e390 * _e390) / (2f * _e366));
                                } else {
                                    phi_471_ = ((_e390 - (0.5f * _e362)) / _e361);
                                }
                                let _e399 = phi_471_;
                                if (_e387 < 0f) {
                                    phi_477_ = (1f - _e399);
                                } else {
                                    phi_477_ = _e399;
                                }
                                let _e403 = phi_477_;
                                phi_478_ = _e403;
                                break;
                            }
                        }
                        let _e405 = phi_478_;
                        phi_482_ = _e405;
                        if _e269 {
                            phi_482_ = (1f - _e405);
                        }
                        let _e408 = phi_482_;
                        let _e426 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e259.z & 65535u)).x), ((((_e259.z & 32768u) << u32(16u)) | 2139095040u) | ((_e259.z & 1023u) << u32(13u))), ((_e259.z & 32767u) > 31744u)));
                        let _e428 = (_e259.z >> u32(16u));
                        let _e444 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e428 & 65535u)).x), ((((_e428 & 32768u) << u32(16u)) | 2139095040u) | ((_e428 & 1023u) << u32(13u))), ((_e428 & 32767u) > 31744u)));
                        let _e461 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e259.w & 65535u)).x), ((((_e259.w & 32768u) << u32(16u)) | 2139095040u) | ((_e259.w & 1023u) << u32(13u))), ((_e259.w & 32767u) > 31744u)));
                        let _e463 = (_e259.w >> u32(16u));
                        let _e479 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e463 & 65535u)).x), ((((_e463 & 32768u) << u32(16u)) | 2139095040u) | ((_e463 & 1023u) << u32(13u))), ((_e463 & 32767u) > 31744u)));
                        phi_553_ = _e242;
                        if (_e426 > 0f) {
                            let _e482 = in_u002e_var_u002e_TEXCOORD0_1[1i];
                            phi_553_ = (_e242 * smoothstep(0f, _e426, (_e482 - _e251.y)));
                        }
                        let _e488 = phi_553_;
                        phi_565_ = _e488;
                        if (_e444 > 0f) {
                            let _e494 = in_u002e_var_u002e_TEXCOORD0_1[1i];
                            phi_565_ = (_e488 * smoothstep(0f, _e444, ((_e251.y + _e251.w) - _e494)));
                        }
                        let _e499 = phi_565_;
                        phi_575_ = _e499;
                        if (_e461 > 0f) {
                            let _e502 = in_u002e_var_u002e_TEXCOORD0_1[0i];
                            phi_575_ = (_e499 * smoothstep(0f, _e461, (_e502 - _e251.x)));
                        }
                        let _e508 = phi_575_;
                        phi_587_ = _e508;
                        if (_e479 > 0f) {
                            let _e514 = in_u002e_var_u002e_TEXCOORD0_1[0i];
                            phi_587_ = (_e508 * smoothstep(0f, _e479, ((_e251.x + _e251.z) - _e514)));
                        }
                        let _e519 = phi_587_;
                        phi_299_ = _e519;
                        phi_302_ = min(_e244, _e408);
                    } else {
                        let _e538 = (_e259.z >> u32(16u));
                        let _e571 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e259.w & 65535u)).x), ((((_e259.w & 32768u) << u32(16u)) | 2139095040u) | ((_e259.w & 1023u) << u32(13u))), ((_e259.w & 32767u) > 31744u)));
                        let _e573 = (_e259.w >> u32(16u));
                        let _e589 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e573 & 65535u)).x), ((((_e573 & 32768u) << u32(16u)) | 2139095040u) | ((_e573 & 1023u) << u32(13u))), ((_e573 & 32767u) > 31744u)));
                        if (_e267 == 1u) {
                            let _e597 = clamp(((dot(_e75, _e263.xy) - _e263.z) * _e263.w), 0f, 1f);
                            switch i32(0u) {
                                default: {
                                    let _e599 = (_e589 - _e571);
                                    if (abs(_e599) > 0.00001f) {
                                        let _e604 = clamp(((_e597 - _e571) / _e599), 0f, 1f);
                                        phi_675_ = ((_e604 * _e604) * (3f - (2f * _e604)));
                                        break;
                                    }
                                    phi_675_ = select(0f, 1f, (_e597 >= _e571));
                                    break;
                                }
                            }
                            let _e612 = phi_675_;
                            phi_716_ = _e612;
                        } else {
                            if (_e267 == 2u) {
                                let _e618 = length(((_e75 - _e263.xy) * _e263.zw));
                                switch i32(0u) {
                                    default: {
                                        let _e620 = (_e589 - _e571);
                                        if (abs(_e620) > 0.00001f) {
                                            let _e625 = clamp(((_e618 - _e571) / _e620), 0f, 1f);
                                            phi_701_ = ((_e625 * _e625) * (3f - (2f * _e625)));
                                            break;
                                        }
                                        phi_701_ = select(0f, 1f, (_e618 >= _e571));
                                        break;
                                    }
                                }
                                let _e633 = phi_701_;
                                phi_715_ = _e633;
                            } else {
                                let _e643 = textureSampleLevel(g_mask_tex, g_mask_smp, mix(_e263.xy, _e263.zw, clamp(((_e75 - _e251.xy) / max(_e251.zw, vec2<f32>(0.0001f, 0.0001f))), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f))), 0f);
                                phi_715_ = (1f - _e643.w);
                            }
                            let _e647 = phi_715_;
                            phi_716_ = _e647;
                        }
                        let _e649 = phi_716_;
                        phi_720_ = _e649;
                        if _e269 {
                            phi_720_ = (1f - _e649);
                        }
                        let _e652 = phi_720_;
                        phi_299_ = (_e242 * clamp(mix(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e259.z & 65535u)).x), ((((_e259.z & 32768u) << u32(16u)) | 2139095040u) | ((_e259.z & 1023u) << u32(13u))), ((_e259.z & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e538 & 65535u)).x), ((((_e538 & 32768u) << u32(16u)) | 2139095040u) | ((_e538 & 1023u) << u32(13u))), ((_e538 & 32767u) > 31744u))), _e652), 0f, 1f));
                        phi_302_ = _e244;
                    }
                    let _e657 = phi_299_;
                    let _e659 = phi_302_;
                    local_2 = _e657;
                    local_3 = _e659;
                    local_4 = _e259.x;
                    continue;
                } else {
                    break;
                }
                continuing {
                    let _e822 = local_2;
                    phi_298_ = _e822;
                    let _e825 = local_3;
                    phi_301_ = _e825;
                    let _e828 = local_4;
                    phi_303_ = _e828;
                }
            }
            let _e662 = local;
            let _e664 = local_1;
            let _e665 = (_e662 * _e664);
            phi_741_ = _e665;
            if ((_e82 & 32u) != 0u) {
                let _e669 = in_u002e_var_u002e_TEXCOORD0_1[0i];
                let _e671 = in_u002e_var_u002e_TEXCOORD3_1[0i];
                let _e674 = in_u002e_var_u002e_TEXCOORD3_1[1i];
                phi_741_ = (_e665 * clamp((0.5f + min((_e669 - _e671), (_e674 - _e669))), 0f, 1f));
            }
            let _e681 = phi_741_;
            if (_e681 <= 0f) {
                phi_887_ = vec4<f32>(0f, 0f, 0f, 0f);
                break;
            }
            let _e683 = textureSampleLevel(g_subpixel_atlas, g_subpixel_smp, _e76, 0f);
            if ((_e82 & 268435456u) != 0u) {
                if ((_e82 & 134217728u) != 0u) {
                    phi_760_ = _e683.x;
                } else {
                    phi_760_ = _e683.w;
                }
                let _e691 = phi_760_;
                let _e693 = in_u002e_var_u002e_TEXCOORD3_1[3i];
                phi_785_ = _e78;
                phi_786_ = _e693;
                if ((_e82 & 33u) == 1u) {
                    let _e697 = in_u002e_var_u002e_TEXCOORD0_1[0i];
                    let _e699 = in_u002e_var_u002e_TEXCOORD7_1[0i];
                    let _e702 = in_u002e_var_u002e_TEXCOORD7_1[1i];
                    let _e704 = in_u002e_var_u002e_TEXCOORD7_1[2i];
                    let _e709 = mix(_e78, _e79, vec4(smoothstep(_e702, max(_e704, (_e702 + 0.5f)), (_e697 - _e699))));
                    phi_785_ = _e709;
                    phi_786_ = pow(clamp(dot(_e709.xyz, vec3<f32>(0.2126f, 0.7152f, 0.0722f)), 0f, 1f), 0.45454544f);
                }
                let _e715 = phi_785_;
                let _e717 = phi_786_;
                phi_792_ = false;
                if ((_e82 & 16u) != 0u) {
                    phi_792_ = (_e691 > 0f);
                }
                let _e722 = phi_792_;
                phi_808_ = _e691;
                if _e722 {
                    let _e723 = clamp(_e691, 0f, 1f);
                    let _e725 = (1f - (2f * _e717));
                    phi_808_ = (_e723 + ((_e723 * (1f - _e723)) * ((select(0.46f, 0.76f, (_e725 >= 0f)) * _e725) + (0.42f * (_e723 - 0.5f)))));
                }
                let _e737 = phi_808_;
                let _e741 = clamp(((_e737 * _e715.w) * _e681), 0f, 1f);
                if ((_e82 & 2147483648u) != 0u) {
                    let _e745 = clamp(_e715.xyz, vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                    if (_e745.x <= 0.0031308f) {
                        phi_830_ = (_e745.x * 12.92f);
                    } else {
                        phi_830_ = ((1.055f * pow(max(_e745.x, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e754 = phi_830_;
                    if (_e745.y <= 0.0031308f) {
                        phi_841_ = (_e745.y * 12.92f);
                    } else {
                        phi_841_ = ((1.055f * pow(max(_e745.y, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e763 = phi_841_;
                    if (_e745.z <= 0.0031308f) {
                        phi_852_ = (_e745.z * 12.92f);
                    } else {
                        phi_852_ = ((1.055f * pow(max(_e745.z, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e772 = phi_852_;
                    phi_855_ = vec3<f32>(_e754, _e763, _e772);
                } else {
                    phi_855_ = _e715.xyz;
                }
                let _e776 = phi_855_;
                let _e777 = (_e776 * _e741);
                phi_887_ = vec4<f32>(_e777.x, _e777.y, _e777.z, _e741);
                break;
            }
            phi_881_ = _e683;
            if ((_e82 & 16u) != 0u) {
                let _e785 = in_u002e_var_u002e_TEXCOORD3_1[3i];
                let _e786 = (2f * _e785);
                let _e796 = mix(_e683, (_e683 * (vec4<f32>(2f, 2f, 2f, 2f) - _e683)), vec4((clamp((1f - _e786), 0f, 1f) * 0.36f)));
                phi_881_ = mix(_e796, (_e796 * _e796), vec4((clamp((_e786 - 1f), 0f, 1f) * 0.16f)));
            }
            let _e801 = phi_881_;
            let _e803 = in_u002e_var_u002e_TEXCOORD3_1[2i];
            phi_887_ = clamp((_e801 * (_e803 * _e681)), vec4<f32>(0f, 0f, 0f, 0f), vec4<f32>(1f, 1f, 1f, 1f));
            break;
        }
    }
    let _e808 = phi_887_;
    out_u002e_var_u002e_SV_Target0_ = _e808;
    return;
}

@fragment
fn ps_main(@location(0) in_u002e_var_u002e_TEXCOORD0_: vec2<f32>, @location(1) in_u002e_var_u002e_TEXCOORD1_: vec2<f32>, @location(2) @interpolate(flat) in_u002e_var_u002e_TEXCOORD2_: vec4<f32>, @location(3) @interpolate(flat) in_u002e_var_u002e_TEXCOORD3_: vec4<f32>, @location(4) @interpolate(flat) in_u002e_var_u002e_TEXCOORD4_: vec4<u32>, @location(5) @interpolate(flat) in_u002e_var_u002e_TEXCOORD5_: vec4<f32>, @location(6) @interpolate(flat) in_u002e_var_u002e_TEXCOORD6_: vec4<f32>, @location(7) @interpolate(flat) in_u002e_var_u002e_TEXCOORD7_: vec4<f32>) -> @location(0) vec4<f32> {
    in_u002e_var_u002e_TEXCOORD0_1 = in_u002e_var_u002e_TEXCOORD0_;
    in_u002e_var_u002e_TEXCOORD1_1 = in_u002e_var_u002e_TEXCOORD1_;
    in_u002e_var_u002e_TEXCOORD2_1 = in_u002e_var_u002e_TEXCOORD2_;
    in_u002e_var_u002e_TEXCOORD3_1 = in_u002e_var_u002e_TEXCOORD3_;
    in_u002e_var_u002e_TEXCOORD4_1 = in_u002e_var_u002e_TEXCOORD4_;
    in_u002e_var_u002e_TEXCOORD5_1 = in_u002e_var_u002e_TEXCOORD5_;
    in_u002e_var_u002e_TEXCOORD6_1 = in_u002e_var_u002e_TEXCOORD6_;
    in_u002e_var_u002e_TEXCOORD7_1 = in_u002e_var_u002e_TEXCOORD7_;
    ps_main_1();
    let _e17 = out_u002e_var_u002e_SV_Target0_;
    return _e17;
}
