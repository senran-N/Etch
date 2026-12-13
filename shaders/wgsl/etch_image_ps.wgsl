// HLSL source SHA-256 5f2141f2ebe5037886f90df7a864105612e93d593e6504bfeaf9ad9190e98ce4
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
var<storage> g_clip_shapes: type_u002e_StructuredBuffer_u002e_ClipShapeGpu;
var<private> in_u002e_var_u002e_TEXCOORD0_1: vec2<f32>;
var<private> in_u002e_var_u002e_TEXCOORD1_1: vec4<f32>;
var<private> in_u002e_var_u002e_TEXCOORD2_1: vec4<f32>;
var<private> in_u002e_var_u002e_TEXCOORD3_1: vec4<f32>;
var<private> in_u002e_var_u002e_TEXCOORD4_1: vec4<f32>;
var<private> in_u002e_var_u002e_TEXCOORD5_1: vec4<f32>;
var<private> in_u002e_var_u002e_TEXCOORD6_1: vec4<f32>;
var<private> in_u002e_var_u002e_TEXCOORD7_1: vec4<f32>;
var<private> in_u002e_var_u002e_TEXCOORD8_1: vec4<u32>;
var<private> in_u002e_var_u002e_TEXCOORD9_1: vec2<u32>;
var<private> out_u002e_var_u002e_SV_Target0_: vec4<f32>;

fn ps_main_1() {
    var phi_172_: bool;
    var phi_188_: vec2<f32>;
    var phi_196_: f32;
    var phi_259_: vec4<f32>;
    var phi_261_: vec4<f32>;
    var phi_262_: f32;
    var phi_271_: bool;
    var phi_318_: f32;
    var phi_324_: f32;
    var phi_325_: f32;
    var phi_333_: f32;
    var phi_335_: f32;
    var phi_338_: f32;
    var phi_340_: u32;
    var phi_378_: vec2<f32>;
    var phi_386_: f32;
    var phi_449_: vec4<f32>;
    var phi_451_: vec4<f32>;
    var phi_452_: f32;
    var phi_461_: bool;
    var phi_508_: f32;
    var phi_514_: f32;
    var phi_515_: f32;
    var phi_519_: f32;
    var phi_590_: f32;
    var phi_602_: f32;
    var phi_612_: f32;
    var phi_624_: f32;
    var phi_712_: f32;
    var phi_738_: f32;
    var phi_752_: f32;
    var phi_753_: f32;
    var phi_757_: f32;
    var phi_336_: f32;
    var phi_339_: f32;
    var local: f32;
    var local_1: f32;
    var phi_767_: bool;
    var phi_782_: f32;
    var phi_872_: vec4<f32>;
    var phi_884_: vec2<f32>;
    var phi_892_: f32;
    var phi_955_: vec4<f32>;
    var phi_957_: vec4<f32>;
    var phi_958_: f32;
    var phi_974_: bool;
    var phi_1021_: f32;
    var phi_1027_: f32;
    var phi_1028_: f32;
    var local_2: bool;
    var phi_1041_: bool;
    var local_3: f32;
    var phi_1088_: f32;
    var phi_1094_: f32;
    var phi_1095_: f32;
    var phi_1096_: f32;
    var phi_1136_: vec4<f32>;
    var phi_1211_: vec4<f32>;
    var phi_1244_: vec4<f32>;
    var phi_1245_: vec4<f32>;
    var phi_1246_: f32;
    var phi_1278_: f32;
    var phi_1288_: f32;
    var phi_1298_: f32;
    var phi_1315_: vec4<f32>;
    var phi_1336_: f32;
    var phi_1347_: f32;
    var phi_1358_: f32;
    var phi_1363_: vec4<f32>;
    var phi_1375_: vec2<f32>;
    var phi_1383_: f32;
    var phi_1446_: vec4<f32>;
    var phi_1448_: vec4<f32>;
    var phi_1449_: f32;
    var phi_1465_: bool;
    var phi_1512_: f32;
    var phi_1518_: f32;
    var phi_1519_: f32;
    var local_4: bool;
    var phi_1532_: bool;
    var local_5: f32;
    var phi_1579_: f32;
    var phi_1585_: f32;
    var phi_1586_: f32;
    var phi_1587_: f32;
    var phi_1675_: vec4<f32>;
    var phi_1742_: vec4<f32>;
    var phi_1762_: vec2<f32>;
    var phi_1770_: f32;
    var phi_1833_: vec4<f32>;
    var phi_1835_: vec4<f32>;
    var phi_1836_: f32;
    var phi_1849_: bool;
    var phi_1896_: f32;
    var phi_1902_: f32;
    var phi_1903_: f32;
    var phi_1908_: vec4<f32>;
    var phi_1909_: vec4<f32>;
    var phi_1910_: vec4<f32>;
    var phi_1918_: bool;
    var phi_1936_: f32;
    var phi_1947_: f32;
    var phi_1958_: f32;
    var phi_1962_: vec4<f32>;
    var phi_1963_: vec4<f32>;
    var local_6: f32;
    var local_7: f32;
    var local_8: u32;

    let _e104 = in_u002e_var_u002e_TEXCOORD0_1;
    let _e105 = in_u002e_var_u002e_TEXCOORD1_1;
    let _e106 = in_u002e_var_u002e_TEXCOORD2_1;
    let _e107 = in_u002e_var_u002e_TEXCOORD3_1;
    let _e108 = in_u002e_var_u002e_TEXCOORD4_1;
    let _e109 = in_u002e_var_u002e_TEXCOORD5_1;
    let _e110 = in_u002e_var_u002e_TEXCOORD6_1;
    switch i32(0u) {
        default: {
            let _e113 = in_u002e_var_u002e_TEXCOORD8_1[0i];
            let _e115 = in_u002e_var_u002e_TEXCOORD8_1[1i];
            let _e117 = in_u002e_var_u002e_TEXCOORD8_1[2i];
            let _e119 = in_u002e_var_u002e_TEXCOORD8_1[3i];
            let _e120 = bitcast<f32>(_e119);
            let _e124 = in_u002e_var_u002e_TEXCOORD9_1[0i];
            let _e125 = _e106.zw;
            let _e126 = _e106.xy;
            let _e129 = (max((_e125 - _e126), vec2<f32>(0f, 0f)) * 0.5f);
            let _e132 = (_e104 - ((_e126 + _e125) * 0.5f));
            phi_172_ = false;
            if ((_e115 & 4u) != 0u) {
                phi_172_ = (_e120 != 0f);
            }
            let _e135 = phi_172_;
            if _e135 {
                let _e137 = vec4(abs(_e120));
                switch i32(0u) {
                    default: {
                        if (_e132.x > 0f) {
                            phi_188_ = _e137.zy;
                        } else {
                            phi_188_ = _e137.wx;
                        }
                        let _e145 = phi_188_;
                        if (_e132.y > 0f) {
                            phi_196_ = _e145.x;
                        } else {
                            phi_196_ = _e145.y;
                        }
                        let _e151 = phi_196_;
                        let _e155 = clamp(_e151, 0f, min(_e129.x, _e129.y));
                        let _e159 = ((abs(_e132) - _e129) + vec2(_e155));
                        if (min(_e159.x, _e159.y) <= 0f) {
                            phi_261_ = vec4<f32>(1f, 0f, 0f, 0f);
                            phi_262_ = (max(_e159.x, _e159.y) - _e155);
                            break;
                        }
                        if (_e155 == 0f) {
                            phi_261_ = vec4<f32>(1f, 0f, 0f, 0f);
                            phi_262_ = length(_e159);
                            break;
                        }
                        let _e168 = max(_e155, 1f);
                        if (_e120 < 0f) {
                            let _e172 = sqrt(length((_e159 * _e159)));
                            if (_e172 < 0.001f) {
                                phi_261_ = vec4<f32>(1f, 0f, 0f, 0f);
                                phi_262_ = (_e172 - _e155);
                                break;
                            }
                            let _e176 = (_e159 / vec2(_e172));
                            let _e178 = ((_e176 * _e176) * _e176);
                            let _e180 = inverseSqrt(dot(_e178, _e178));
                            let _e191 = (_e178 * _e180);
                            phi_261_ = vec4<f32>(_e191.x, _e191.y, (((((3f / _e168) * (((_e176.x * _e176.x) * _e176.y) * _e176.y)) * _e180) * _e180) * _e180), 0f);
                            phi_262_ = ((_e172 - _e155) * _e180);
                            break;
                        }
                        let _e197 = length(_e159);
                        phi_259_ = vec4<f32>(1f, 0f, 0f, 0f);
                        if (_e197 > 0.00001f) {
                            let _e200 = (_e159 / vec2(_e197));
                            phi_259_ = vec4<f32>(_e200.x, _e200.y, (1f / _e168), 0f);
                        }
                        let _e205 = phi_259_;
                        phi_261_ = _e205;
                        phi_262_ = (_e197 - _e155);
                        break;
                    }
                }
                let _e208 = phi_261_;
                let _e210 = phi_262_;
                switch i32(0u) {
                    default: {
                        phi_271_ = true;
                        if (_e208.z != 0f) {
                            phi_271_ = (abs(_e210) >= 0.75f);
                        }
                        let _e217 = phi_271_;
                        if _e217 {
                            phi_325_ = clamp((0.5f - _e210), 0f, 1f);
                            break;
                        }
                        let _e222 = max(_e208.x, _e208.y);
                        let _e223 = min(_e208.x, _e208.y);
                        let _e225 = (0.5f * (_e222 + _e223));
                        let _e227 = max((_e222 * _e223), 0.00000001f);
                        let _e229 = abs(_e210);
                        let _e233 = min((1f / _e222), (max((_e225 - _e229), 0f) / _e227));
                        let _e238 = (((0.5f - (_e223 * _e229)) / _e222) - (0.5f * _e233));
                        let _e248 = (_e210 + (((0.5f * _e208.z) * (((_e233 * _e233) * 0.083333336f) + (_e238 * _e238))) * clamp((_e233 * 64f), 0f, 1f)));
                        let _e251 = max((_e225 - abs(_e248)), 0f);
                        if (_e251 < _e223) {
                            phi_318_ = ((_e251 * _e251) / (2f * _e227));
                        } else {
                            phi_318_ = ((_e251 - (0.5f * _e223)) / _e222);
                        }
                        let _e260 = phi_318_;
                        if (_e248 < 0f) {
                            phi_324_ = (1f - _e260);
                        } else {
                            phi_324_ = _e260;
                        }
                        let _e264 = phi_324_;
                        phi_325_ = _e264;
                        break;
                    }
                }
                let _e266 = phi_325_;
                phi_333_ = _e266;
            } else {
                let _e268 = (abs(_e132) - _e129);
                phi_333_ = clamp((0.5f - max(_e268.x, _e268.y)), 0f, 1f);
            }
            let _e275 = phi_333_;
            phi_335_ = 1f;
            phi_338_ = _e275;
            phi_340_ = _e124;
            loop {
                let _e277 = phi_335_;
                let _e279 = phi_338_;
                let _e281 = phi_340_;
                local = _e279;
                local_1 = _e277;
                if (_e281 != 0u) {
                    let _e286 = g_clip_shapes.member[_e281].bounds;
                    let _e290 = g_clip_shapes.member[_e281].radii;
                    let _e294 = g_clip_shapes.member[_e281].meta_;
                    let _e298 = g_clip_shapes.member[_e281].mask_params;
                    let _e302 = ((_e294.y >> u32(1u)) & 7u);
                    let _e304 = ((_e294.y & 16u) != 0u);
                    if (_e302 == 0u) {
                        let _e307 = (_e286.zw * 0.5f);
                        let _e310 = ((_e104 - _e286.xy) - _e307);
                        switch i32(0u) {
                            default: {
                                if (_e310.x > 0f) {
                                    phi_378_ = _e290.zy;
                                } else {
                                    phi_378_ = _e290.wx;
                                }
                                let _e319 = phi_378_;
                                if (_e310.y > 0f) {
                                    phi_386_ = _e319.x;
                                } else {
                                    phi_386_ = _e319.y;
                                }
                                let _e325 = phi_386_;
                                let _e329 = clamp(_e325, 0f, min(_e307.x, _e307.y));
                                let _e333 = ((abs(_e310) - _e307) + vec2(_e329));
                                if (min(_e333.x, _e333.y) <= 0f) {
                                    phi_451_ = vec4<f32>(1f, 0f, 0f, 0f);
                                    phi_452_ = (max(_e333.x, _e333.y) - _e329);
                                    break;
                                }
                                if (_e329 == 0f) {
                                    phi_451_ = vec4<f32>(1f, 0f, 0f, 0f);
                                    phi_452_ = length(_e333);
                                    break;
                                }
                                let _e342 = max(_e329, 1f);
                                if ((_e294.y & 1u) != 0u) {
                                    let _e346 = sqrt(length((_e333 * _e333)));
                                    if (_e346 < 0.001f) {
                                        phi_451_ = vec4<f32>(1f, 0f, 0f, 0f);
                                        phi_452_ = (_e346 - _e329);
                                        break;
                                    }
                                    let _e350 = (_e333 / vec2(_e346));
                                    let _e352 = ((_e350 * _e350) * _e350);
                                    let _e354 = inverseSqrt(dot(_e352, _e352));
                                    let _e365 = (_e352 * _e354);
                                    phi_451_ = vec4<f32>(_e365.x, _e365.y, (((((3f / _e342) * (((_e350.x * _e350.x) * _e350.y) * _e350.y)) * _e354) * _e354) * _e354), 0f);
                                    phi_452_ = ((_e346 - _e329) * _e354);
                                    break;
                                }
                                let _e371 = length(_e333);
                                phi_449_ = vec4<f32>(1f, 0f, 0f, 0f);
                                if (_e371 > 0.00001f) {
                                    let _e374 = (_e333 / vec2(_e371));
                                    phi_449_ = vec4<f32>(_e374.x, _e374.y, (1f / _e342), 0f);
                                }
                                let _e379 = phi_449_;
                                phi_451_ = _e379;
                                phi_452_ = (_e371 - _e329);
                                break;
                            }
                        }
                        let _e382 = phi_451_;
                        let _e384 = phi_452_;
                        switch i32(0u) {
                            default: {
                                phi_461_ = true;
                                if (_e382.z != 0f) {
                                    phi_461_ = (abs(_e384) >= 0.75f);
                                }
                                let _e391 = phi_461_;
                                if _e391 {
                                    phi_515_ = clamp((0.5f - _e384), 0f, 1f);
                                    break;
                                }
                                let _e396 = max(_e382.x, _e382.y);
                                let _e397 = min(_e382.x, _e382.y);
                                let _e399 = (0.5f * (_e396 + _e397));
                                let _e401 = max((_e396 * _e397), 0.00000001f);
                                let _e403 = abs(_e384);
                                let _e407 = min((1f / _e396), (max((_e399 - _e403), 0f) / _e401));
                                let _e412 = (((0.5f - (_e397 * _e403)) / _e396) - (0.5f * _e407));
                                let _e422 = (_e384 + (((0.5f * _e382.z) * (((_e407 * _e407) * 0.083333336f) + (_e412 * _e412))) * clamp((_e407 * 64f), 0f, 1f)));
                                let _e425 = max((_e399 - abs(_e422)), 0f);
                                if (_e425 < _e397) {
                                    phi_508_ = ((_e425 * _e425) / (2f * _e401));
                                } else {
                                    phi_508_ = ((_e425 - (0.5f * _e397)) / _e396);
                                }
                                let _e434 = phi_508_;
                                if (_e422 < 0f) {
                                    phi_514_ = (1f - _e434);
                                } else {
                                    phi_514_ = _e434;
                                }
                                let _e438 = phi_514_;
                                phi_515_ = _e438;
                                break;
                            }
                        }
                        let _e440 = phi_515_;
                        phi_519_ = _e440;
                        if _e304 {
                            phi_519_ = (1f - _e440);
                        }
                        let _e443 = phi_519_;
                        let _e461 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e294.z & 65535u)).x), ((((_e294.z & 32768u) << u32(16u)) | 2139095040u) | ((_e294.z & 1023u) << u32(13u))), ((_e294.z & 32767u) > 31744u)));
                        let _e463 = (_e294.z >> u32(16u));
                        let _e479 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e463 & 65535u)).x), ((((_e463 & 32768u) << u32(16u)) | 2139095040u) | ((_e463 & 1023u) << u32(13u))), ((_e463 & 32767u) > 31744u)));
                        let _e496 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e294.w & 65535u)).x), ((((_e294.w & 32768u) << u32(16u)) | 2139095040u) | ((_e294.w & 1023u) << u32(13u))), ((_e294.w & 32767u) > 31744u)));
                        let _e498 = (_e294.w >> u32(16u));
                        let _e514 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e498 & 65535u)).x), ((((_e498 & 32768u) << u32(16u)) | 2139095040u) | ((_e498 & 1023u) << u32(13u))), ((_e498 & 32767u) > 31744u)));
                        phi_590_ = _e277;
                        if (_e461 > 0f) {
                            let _e517 = in_u002e_var_u002e_TEXCOORD0_1[1i];
                            phi_590_ = (_e277 * smoothstep(0f, _e461, (_e517 - _e286.y)));
                        }
                        let _e523 = phi_590_;
                        phi_602_ = _e523;
                        if (_e479 > 0f) {
                            let _e529 = in_u002e_var_u002e_TEXCOORD0_1[1i];
                            phi_602_ = (_e523 * smoothstep(0f, _e479, ((_e286.y + _e286.w) - _e529)));
                        }
                        let _e534 = phi_602_;
                        phi_612_ = _e534;
                        if (_e496 > 0f) {
                            let _e537 = in_u002e_var_u002e_TEXCOORD0_1[0i];
                            phi_612_ = (_e534 * smoothstep(0f, _e496, (_e537 - _e286.x)));
                        }
                        let _e543 = phi_612_;
                        phi_624_ = _e543;
                        if (_e514 > 0f) {
                            let _e549 = in_u002e_var_u002e_TEXCOORD0_1[0i];
                            phi_624_ = (_e543 * smoothstep(0f, _e514, ((_e286.x + _e286.z) - _e549)));
                        }
                        let _e554 = phi_624_;
                        phi_336_ = _e554;
                        phi_339_ = min(_e279, _e443);
                    } else {
                        let _e573 = (_e294.z >> u32(16u));
                        let _e606 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e294.w & 65535u)).x), ((((_e294.w & 32768u) << u32(16u)) | 2139095040u) | ((_e294.w & 1023u) << u32(13u))), ((_e294.w & 32767u) > 31744u)));
                        let _e608 = (_e294.w >> u32(16u));
                        let _e624 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e608 & 65535u)).x), ((((_e608 & 32768u) << u32(16u)) | 2139095040u) | ((_e608 & 1023u) << u32(13u))), ((_e608 & 32767u) > 31744u)));
                        if (_e302 == 1u) {
                            let _e632 = clamp(((dot(_e104, _e298.xy) - _e298.z) * _e298.w), 0f, 1f);
                            switch i32(0u) {
                                default: {
                                    let _e634 = (_e624 - _e606);
                                    if (abs(_e634) > 0.00001f) {
                                        let _e639 = clamp(((_e632 - _e606) / _e634), 0f, 1f);
                                        phi_712_ = ((_e639 * _e639) * (3f - (2f * _e639)));
                                        break;
                                    }
                                    phi_712_ = select(0f, 1f, (_e632 >= _e606));
                                    break;
                                }
                            }
                            let _e647 = phi_712_;
                            phi_753_ = _e647;
                        } else {
                            if (_e302 == 2u) {
                                let _e653 = length(((_e104 - _e298.xy) * _e298.zw));
                                switch i32(0u) {
                                    default: {
                                        let _e655 = (_e624 - _e606);
                                        if (abs(_e655) > 0.00001f) {
                                            let _e660 = clamp(((_e653 - _e606) / _e655), 0f, 1f);
                                            phi_738_ = ((_e660 * _e660) * (3f - (2f * _e660)));
                                            break;
                                        }
                                        phi_738_ = select(0f, 1f, (_e653 >= _e606));
                                        break;
                                    }
                                }
                                let _e668 = phi_738_;
                                phi_752_ = _e668;
                            } else {
                                let _e678 = textureSampleLevel(g_mask_tex, g_mask_smp, mix(_e298.xy, _e298.zw, clamp(((_e104 - _e286.xy) / max(_e286.zw, vec2<f32>(0.0001f, 0.0001f))), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f))), 0f);
                                phi_752_ = (1f - _e678.w);
                            }
                            let _e682 = phi_752_;
                            phi_753_ = _e682;
                        }
                        let _e684 = phi_753_;
                        phi_757_ = _e684;
                        if _e304 {
                            phi_757_ = (1f - _e684);
                        }
                        let _e687 = phi_757_;
                        phi_336_ = (_e277 * clamp(mix(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e294.z & 65535u)).x), ((((_e294.z & 32768u) << u32(16u)) | 2139095040u) | ((_e294.z & 1023u) << u32(13u))), ((_e294.z & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e573 & 65535u)).x), ((((_e573 & 32768u) << u32(16u)) | 2139095040u) | ((_e573 & 1023u) << u32(13u))), ((_e573 & 32767u) > 31744u))), _e687), 0f, 1f));
                        phi_339_ = _e279;
                    }
                    let _e692 = phi_336_;
                    let _e694 = phi_339_;
                    local_6 = _e692;
                    local_7 = _e694;
                    local_8 = _e294.x;
                    continue;
                } else {
                    break;
                }
                continuing {
                    let _e1662 = local_6;
                    phi_335_ = _e1662;
                    let _e1665 = local_7;
                    phi_338_ = _e1665;
                    let _e1668 = local_8;
                    phi_340_ = _e1668;
                }
            }
            let _e697 = local;
            let _e699 = local_1;
            let _e700 = (_e697 * _e699);
            let _e701 = (_e113 == 3u);
            phi_767_ = false;
            if _e701 {
                phi_767_ = ((_e115 & 32u) != 0u);
            }
            let _e705 = phi_767_;
            phi_782_ = _e700;
            if _e705 {
                let _e707 = in_u002e_var_u002e_TEXCOORD0_1[0i];
                let _e709 = in_u002e_var_u002e_TEXCOORD7_1[0i];
                let _e712 = in_u002e_var_u002e_TEXCOORD7_1[1i];
                phi_782_ = (_e700 * clamp((0.5f + min((_e707 - _e709), (_e712 - _e707))), 0f, 1f));
            }
            let _e719 = phi_782_;
            if (_e719 <= 0f) {
                phi_1963_ = vec4<f32>(0f, 0f, 0f, 0f);
                break;
            }
            let _e722 = max(_e105.zw, vec2<f32>(0.0001f, 0.0001f));
            let _e723 = (_e722 * 0.5f);
            let _e724 = _e105.xy;
            let _e726 = (_e104 - (_e724 + _e723));
            if _e701 {
                let _e730 = _e110.xy;
                let _e731 = _e110.zw;
                let _e732 = mix(_e730, _e731, clamp(((_e104 - _e724) / _e722), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f)));
                let _e733 = (_e731 - _e730);
                let _e737 = vec2<f32>((_e733.x / _e722.x), 0f);
                let _e741 = vec2<f32>(0f, (_e733.y / _e722.y));
                switch i32(0u) {
                    default: {
                        if (_e117 == 1u) {
                            let _e744 = textureSampleGrad(g_tex1_, g_smp1_, _e732, _e737, _e741);
                            phi_872_ = _e744;
                            break;
                        }
                        if (_e117 == 2u) {
                            let _e746 = textureSampleGrad(g_tex2_, g_smp2_, _e732, _e737, _e741);
                            phi_872_ = _e746;
                            break;
                        }
                        if (_e117 == 3u) {
                            let _e748 = textureSampleGrad(g_tex3_, g_smp3_, _e732, _e737, _e741);
                            phi_872_ = _e748;
                            break;
                        }
                        if (_e117 == 4u) {
                            let _e750 = textureSampleGrad(g_tex4_, g_smp4_, _e732, _e737, _e741);
                            phi_872_ = _e750;
                            break;
                        }
                        if (_e117 == 5u) {
                            let _e752 = textureSampleGrad(g_tex5_, g_smp5_, _e732, _e737, _e741);
                            phi_872_ = _e752;
                            break;
                        }
                        if (_e117 == 6u) {
                            let _e754 = textureSampleGrad(g_tex6_, g_smp6_, _e732, _e737, _e741);
                            phi_872_ = _e754;
                            break;
                        }
                        if (_e117 == 7u) {
                            let _e756 = textureSampleGrad(g_tex7_, g_smp7_, _e732, _e737, _e741);
                            phi_872_ = _e756;
                            break;
                        }
                        if (_e117 == 8u) {
                            let _e758 = textureSampleGrad(g_tex8_, g_smp8_, _e732, _e737, _e741);
                            phi_872_ = _e758;
                            break;
                        }
                        let _e759 = textureSampleLevel(g_tex0_, g_smp0_, _e732, 0f);
                        phi_872_ = _e759;
                        break;
                    }
                }
                let _e761 = phi_872_;
                switch i32(0u) {
                    default: {
                        if (_e726.x > 0f) {
                            phi_884_ = _e107.zy;
                        } else {
                            phi_884_ = _e107.wx;
                        }
                        let _e770 = phi_884_;
                        if (_e726.y > 0f) {
                            phi_892_ = _e770.x;
                        } else {
                            phi_892_ = _e770.y;
                        }
                        let _e776 = phi_892_;
                        let _e780 = clamp(_e776, 0f, min(_e723.x, _e723.y));
                        let _e784 = ((abs(_e726) - _e723) + vec2(_e780));
                        if (min(_e784.x, _e784.y) <= 0f) {
                            phi_957_ = vec4<f32>(1f, 0f, 0f, 0f);
                            phi_958_ = (max(_e784.x, _e784.y) - _e780);
                            break;
                        }
                        if (_e780 == 0f) {
                            phi_957_ = vec4<f32>(1f, 0f, 0f, 0f);
                            phi_958_ = length(_e784);
                            break;
                        }
                        let _e793 = max(_e780, 1f);
                        if ((_e115 & 1u) != 0u) {
                            let _e797 = sqrt(length((_e784 * _e784)));
                            if (_e797 < 0.001f) {
                                phi_957_ = vec4<f32>(1f, 0f, 0f, 0f);
                                phi_958_ = (_e797 - _e780);
                                break;
                            }
                            let _e801 = (_e784 / vec2(_e797));
                            let _e803 = ((_e801 * _e801) * _e801);
                            let _e805 = inverseSqrt(dot(_e803, _e803));
                            let _e816 = (_e803 * _e805);
                            phi_957_ = vec4<f32>(_e816.x, _e816.y, (((((3f / _e793) * (((_e801.x * _e801.x) * _e801.y) * _e801.y)) * _e805) * _e805) * _e805), 0f);
                            phi_958_ = ((_e797 - _e780) * _e805);
                            break;
                        }
                        let _e822 = length(_e784);
                        phi_955_ = vec4<f32>(1f, 0f, 0f, 0f);
                        if (_e822 > 0.00001f) {
                            let _e825 = (_e784 / vec2(_e822));
                            phi_955_ = vec4<f32>(_e825.x, _e825.y, (1f / _e793), 0f);
                        }
                        let _e830 = phi_955_;
                        phi_957_ = _e830;
                        phi_958_ = (_e822 - _e780);
                        break;
                    }
                }
                let _e833 = phi_957_;
                let _e835 = phi_958_;
                let _e837 = in_u002e_var_u002e_TEXCOORD7_1[2i];
                let _e839 = in_u002e_var_u002e_TEXCOORD7_1[3i];
                let _e841 = (1f / max(_e839, 0.5f));
                let _e842 = (_e835 * _e841);
                switch i32(0u) {
                    default: {
                        let _e845 = (_e833.z != 0f);
                        phi_974_ = true;
                        local_2 = _e845;
                        local_3 = _e833.z;
                        if _e845 {
                            phi_974_ = (abs(_e842) >= 0.75f);
                        }
                        let _e849 = phi_974_;
                        if _e849 {
                            phi_1028_ = clamp((0.5f - _e842), 0f, 1f);
                            break;
                        }
                        let _e854 = max(_e833.x, _e833.y);
                        let _e855 = min(_e833.x, _e833.y);
                        let _e857 = (0.5f * (_e854 + _e855));
                        let _e859 = max((_e854 * _e855), 0.00000001f);
                        let _e861 = abs(_e842);
                        let _e865 = min((1f / _e854), (max((_e857 - _e861), 0f) / _e859));
                        let _e870 = (((0.5f - (_e855 * _e861)) / _e854) - (0.5f * _e865));
                        let _e880 = (_e842 + (((0.5f * _e833.z) * (((_e865 * _e865) * 0.083333336f) + (_e870 * _e870))) * clamp((_e865 * 64f), 0f, 1f)));
                        let _e883 = max((_e857 - abs(_e880)), 0f);
                        if (_e883 < _e855) {
                            phi_1021_ = ((_e883 * _e883) / (2f * _e859));
                        } else {
                            phi_1021_ = ((_e883 - (0.5f * _e855)) / _e854);
                        }
                        let _e892 = phi_1021_;
                        if (_e880 < 0f) {
                            phi_1027_ = (1f - _e892);
                        } else {
                            phi_1027_ = _e892;
                        }
                        let _e896 = phi_1027_;
                        phi_1028_ = _e896;
                        break;
                    }
                }
                let _e898 = phi_1028_;
                if (_e837 > 0f) {
                    let _e901 = ((_e835 + _e837) * _e841);
                    switch i32(0u) {
                        default: {
                            let _e904 = local_2;
                            phi_1041_ = true;
                            if _e904 {
                                phi_1041_ = (abs(_e901) >= 0.75f);
                            }
                            let _e908 = phi_1041_;
                            if _e908 {
                                phi_1095_ = clamp((0.5f - _e901), 0f, 1f);
                                break;
                            }
                            let _e913 = max(_e833.x, _e833.y);
                            let _e914 = min(_e833.x, _e833.y);
                            let _e916 = (0.5f * (_e913 + _e914));
                            let _e918 = max((_e913 * _e914), 0.00000001f);
                            let _e920 = abs(_e901);
                            let _e924 = min((1f / _e913), (max((_e916 - _e920), 0f) / _e918));
                            let _e929 = (((0.5f - (_e914 * _e920)) / _e913) - (0.5f * _e924));
                            let _e931 = local_3;
                            let _e941 = (_e901 + (((0.5f * _e931) * (((_e924 * _e924) * 0.083333336f) + (_e929 * _e929))) * clamp((_e924 * 64f), 0f, 1f)));
                            let _e944 = max((_e916 - abs(_e941)), 0f);
                            if (_e944 < _e914) {
                                phi_1088_ = ((_e944 * _e944) / (2f * _e918));
                            } else {
                                phi_1088_ = ((_e944 - (0.5f * _e914)) / _e913);
                            }
                            let _e953 = phi_1088_;
                            if (_e941 < 0f) {
                                phi_1094_ = (1f - _e953);
                            } else {
                                phi_1094_ = _e953;
                            }
                            let _e957 = phi_1094_;
                            phi_1095_ = _e957;
                            break;
                        }
                    }
                    let _e959 = phi_1095_;
                    phi_1096_ = _e959;
                } else {
                    phi_1096_ = _e898;
                }
                let _e961 = phi_1096_;
                let _e963 = max((_e898 - _e961), 0f);
                let _e969 = in_u002e_var_u002e_TEXCOORD5_1[3i];
                if ((_e115 & 8u) != 0u) {
                    let _e978 = in_u002e_var_u002e_TEXCOORD4_1[3i];
                    let _e979 = ((_e761.xyz * _e108.xyz) * _e978);
                    phi_1136_ = vec4<f32>(_e979.x, _e979.y, _e979.z, (_e761.w * _e978));
                } else {
                    let _e988 = in_u002e_var_u002e_TEXCOORD4_1[3i];
                    let _e989 = (_e761.w * _e988);
                    let _e993 = ((_e761.xyz * _e108.xyz) * _e989);
                    phi_1136_ = vec4<f32>(_e993.x, _e993.y, _e993.z, _e989);
                }
                let _e999 = phi_1136_;
                phi_1910_ = ((vec4<f32>(_e109.x, _e109.y, _e109.z, 1f) * (_e969 * _e963)) + (_e999 * (_e961 + (_e963 * (1f - _e969)))));
            } else {
                if (_e113 == 5u) {
                    let _e1008 = clamp((_e104 * _e110.xy), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f));
                    switch i32(0u) {
                        default: {
                            if (_e117 == 1u) {
                                let _e1011 = textureSampleLevel(g_tex1_, g_smp1_, _e1008, 0f);
                                phi_1211_ = _e1011;
                                break;
                            }
                            if (_e117 == 2u) {
                                let _e1013 = textureSampleLevel(g_tex2_, g_smp2_, _e1008, 0f);
                                phi_1211_ = _e1013;
                                break;
                            }
                            if (_e117 == 3u) {
                                let _e1015 = textureSampleLevel(g_tex3_, g_smp3_, _e1008, 0f);
                                phi_1211_ = _e1015;
                                break;
                            }
                            if (_e117 == 4u) {
                                let _e1017 = textureSampleLevel(g_tex4_, g_smp4_, _e1008, 0f);
                                phi_1211_ = _e1017;
                                break;
                            }
                            if (_e117 == 5u) {
                                let _e1019 = textureSampleLevel(g_tex5_, g_smp5_, _e1008, 0f);
                                phi_1211_ = _e1019;
                                break;
                            }
                            if (_e117 == 6u) {
                                let _e1021 = textureSampleLevel(g_tex6_, g_smp6_, _e1008, 0f);
                                phi_1211_ = _e1021;
                                break;
                            }
                            if (_e117 == 7u) {
                                let _e1023 = textureSampleLevel(g_tex7_, g_smp7_, _e1008, 0f);
                                phi_1211_ = _e1023;
                                break;
                            }
                            if (_e117 == 8u) {
                                let _e1025 = textureSampleLevel(g_tex8_, g_smp8_, _e1008, 0f);
                                phi_1211_ = _e1025;
                                break;
                            }
                            let _e1026 = textureSampleLevel(g_tex0_, g_smp0_, _e1008, 0f);
                            phi_1211_ = _e1026;
                            break;
                        }
                    }
                    let _e1028 = phi_1211_;
                    let _e1030 = in_u002e_var_u002e_TEXCOORD9_1[1i];
                    phi_1245_ = _e1028;
                    phi_1246_ = 0f;
                    if ((_e1030 >> u32(24u)) != 0u) {
                        phi_1244_ = _e1028;
                        if (_e1028.w > 0.0001f) {
                            let _e1051 = (_e1028.xyz / vec3(_e1028.w));
                            let _e1058 = (max((mix(vec3(dot(_e1051, vec3<f32>(0.2126f, 0.7152f, 0.0722f))), _e1051, vec3((f32((_e1030 & 255u)) * 0.009803922f))) * (f32(((_e1030 >> u32(8u)) & 255u)) * 0.007843138f)), vec3<f32>(0f, 0f, 0f)) * _e1028.w);
                            phi_1244_ = vec4<f32>(_e1058.x, _e1058.y, _e1058.z, _e1028.w);
                        }
                        let _e1065 = phi_1244_;
                        phi_1245_ = _e1065;
                        phi_1246_ = (f32(((_e1030 >> u32(16u)) & 255u)) * 0.00039215686f);
                    }
                    let _e1067 = phi_1245_;
                    let _e1069 = phi_1246_;
                    let _e1072 = in_u002e_var_u002e_TEXCOORD4_1[3i];
                    let _e1073 = (_e108.xyz * _e1072);
                    let _e1080 = (vec4<f32>(_e1073.x, _e1073.y, _e1073.z, _e1072) + (_e1067 * (1f - _e1072)));
                    phi_1363_ = _e1080;
                    if (_e1080.w > 0.0001f) {
                        let _e1086 = clamp((_e1080.xyz / vec3(_e1080.w)), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                        if (_e1086.x <= 0.0031308f) {
                            phi_1278_ = (_e1086.x * 12.92f);
                        } else {
                            phi_1278_ = ((1.055f * pow(max(_e1086.x, 0f), 0.41666666f)) - 0.055f);
                        }
                        let _e1097 = phi_1278_;
                        if (_e1086.y <= 0.0031308f) {
                            phi_1288_ = (_e1086.y * 12.92f);
                        } else {
                            phi_1288_ = ((1.055f * pow(max(_e1086.y, 0f), 0.41666666f)) - 0.055f);
                        }
                        let _e1105 = phi_1288_;
                        if (_e1086.z <= 0.0031308f) {
                            phi_1298_ = (_e1086.z * 12.92f);
                        } else {
                            phi_1298_ = ((1.055f * pow(max(_e1086.z, 0f), 0.41666666f)) - 0.055f);
                        }
                        let _e1113 = phi_1298_;
                        let _e1114 = vec4<f32>(_e1097, _e1105, _e1113, 1f);
                        phi_1315_ = _e1114;
                        if (_e1069 > 0f) {
                            let _e1126 = clamp((_e1114.xyz + vec3(((fract((52.982918f * fract(dot((_e104 + vec2<f32>(17f, 31f)), vec2<f32>(0.06711056f, 0.00583715f))))) - 0.5f) * _e1069))), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                            phi_1315_ = vec4<f32>(_e1126.x, _e1126.y, _e1126.z, _e1114.w);
                        }
                        let _e1133 = phi_1315_;
                        let _e1143 = clamp((_e1133.xyz + vec3(((fract((52.982918f * fract(dot(_e104, vec2<f32>(0.06711056f, 0.00583715f))))) - 0.5f) * 0.003921569f))), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                        if (_e1143.x <= 0.04045f) {
                            phi_1336_ = (_e1143.x * 0.07739938f);
                        } else {
                            phi_1336_ = pow(max(((_e1143.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                        }
                        let _e1152 = phi_1336_;
                        if (_e1143.y <= 0.04045f) {
                            phi_1347_ = (_e1143.y * 0.07739938f);
                        } else {
                            phi_1347_ = pow(max(((_e1143.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                        }
                        let _e1161 = phi_1347_;
                        if (_e1143.z <= 0.04045f) {
                            phi_1358_ = (_e1143.z * 0.07739938f);
                        } else {
                            phi_1358_ = pow(max(((_e1143.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                        }
                        let _e1170 = phi_1358_;
                        let _e1173 = (vec4<f32>(_e1152, _e1161, _e1170, f32()).xyz * _e1080.w);
                        phi_1363_ = vec4<f32>(_e1173.x, _e1173.y, _e1173.z, _e1080.w);
                    }
                    let _e1180 = phi_1363_;
                    switch i32(0u) {
                        default: {
                            if (_e726.x > 0f) {
                                phi_1375_ = _e107.zy;
                            } else {
                                phi_1375_ = _e107.wx;
                            }
                            let _e1189 = phi_1375_;
                            if (_e726.y > 0f) {
                                phi_1383_ = _e1189.x;
                            } else {
                                phi_1383_ = _e1189.y;
                            }
                            let _e1195 = phi_1383_;
                            let _e1199 = clamp(_e1195, 0f, min(_e723.x, _e723.y));
                            let _e1203 = ((abs(_e726) - _e723) + vec2(_e1199));
                            if (min(_e1203.x, _e1203.y) <= 0f) {
                                phi_1448_ = vec4<f32>(1f, 0f, 0f, 0f);
                                phi_1449_ = (max(_e1203.x, _e1203.y) - _e1199);
                                break;
                            }
                            if (_e1199 == 0f) {
                                phi_1448_ = vec4<f32>(1f, 0f, 0f, 0f);
                                phi_1449_ = length(_e1203);
                                break;
                            }
                            let _e1212 = max(_e1199, 1f);
                            if ((_e115 & 32u) != 0u) {
                                let _e1216 = sqrt(length((_e1203 * _e1203)));
                                if (_e1216 < 0.001f) {
                                    phi_1448_ = vec4<f32>(1f, 0f, 0f, 0f);
                                    phi_1449_ = (_e1216 - _e1199);
                                    break;
                                }
                                let _e1220 = (_e1203 / vec2(_e1216));
                                let _e1222 = ((_e1220 * _e1220) * _e1220);
                                let _e1224 = inverseSqrt(dot(_e1222, _e1222));
                                let _e1235 = (_e1222 * _e1224);
                                phi_1448_ = vec4<f32>(_e1235.x, _e1235.y, (((((3f / _e1212) * (((_e1220.x * _e1220.x) * _e1220.y) * _e1220.y)) * _e1224) * _e1224) * _e1224), 0f);
                                phi_1449_ = ((_e1216 - _e1199) * _e1224);
                                break;
                            }
                            let _e1241 = length(_e1203);
                            phi_1446_ = vec4<f32>(1f, 0f, 0f, 0f);
                            if (_e1241 > 0.00001f) {
                                let _e1244 = (_e1203 / vec2(_e1241));
                                phi_1446_ = vec4<f32>(_e1244.x, _e1244.y, (1f / _e1212), 0f);
                            }
                            let _e1249 = phi_1446_;
                            phi_1448_ = _e1249;
                            phi_1449_ = (_e1241 - _e1199);
                            break;
                        }
                    }
                    let _e1252 = phi_1448_;
                    let _e1254 = phi_1449_;
                    let _e1256 = in_u002e_var_u002e_TEXCOORD7_1[2i];
                    let _e1258 = in_u002e_var_u002e_TEXCOORD7_1[3i];
                    let _e1260 = (1f / max(_e1258, 0.5f));
                    let _e1261 = (_e1254 * _e1260);
                    switch i32(0u) {
                        default: {
                            let _e1264 = (_e1252.z != 0f);
                            phi_1465_ = true;
                            local_4 = _e1264;
                            local_5 = _e1252.z;
                            if _e1264 {
                                phi_1465_ = (abs(_e1261) >= 0.75f);
                            }
                            let _e1268 = phi_1465_;
                            if _e1268 {
                                phi_1519_ = clamp((0.5f - _e1261), 0f, 1f);
                                break;
                            }
                            let _e1273 = max(_e1252.x, _e1252.y);
                            let _e1274 = min(_e1252.x, _e1252.y);
                            let _e1276 = (0.5f * (_e1273 + _e1274));
                            let _e1278 = max((_e1273 * _e1274), 0.00000001f);
                            let _e1280 = abs(_e1261);
                            let _e1284 = min((1f / _e1273), (max((_e1276 - _e1280), 0f) / _e1278));
                            let _e1289 = (((0.5f - (_e1274 * _e1280)) / _e1273) - (0.5f * _e1284));
                            let _e1299 = (_e1261 + (((0.5f * _e1252.z) * (((_e1284 * _e1284) * 0.083333336f) + (_e1289 * _e1289))) * clamp((_e1284 * 64f), 0f, 1f)));
                            let _e1302 = max((_e1276 - abs(_e1299)), 0f);
                            if (_e1302 < _e1274) {
                                phi_1512_ = ((_e1302 * _e1302) / (2f * _e1278));
                            } else {
                                phi_1512_ = ((_e1302 - (0.5f * _e1274)) / _e1273);
                            }
                            let _e1311 = phi_1512_;
                            if (_e1299 < 0f) {
                                phi_1518_ = (1f - _e1311);
                            } else {
                                phi_1518_ = _e1311;
                            }
                            let _e1315 = phi_1518_;
                            phi_1519_ = _e1315;
                            break;
                        }
                    }
                    let _e1317 = phi_1519_;
                    if (_e1256 > 0f) {
                        let _e1320 = ((_e1254 + _e1256) * _e1260);
                        switch i32(0u) {
                            default: {
                                let _e1323 = local_4;
                                phi_1532_ = true;
                                if _e1323 {
                                    phi_1532_ = (abs(_e1320) >= 0.75f);
                                }
                                let _e1327 = phi_1532_;
                                if _e1327 {
                                    phi_1586_ = clamp((0.5f - _e1320), 0f, 1f);
                                    break;
                                }
                                let _e1332 = max(_e1252.x, _e1252.y);
                                let _e1333 = min(_e1252.x, _e1252.y);
                                let _e1335 = (0.5f * (_e1332 + _e1333));
                                let _e1337 = max((_e1332 * _e1333), 0.00000001f);
                                let _e1339 = abs(_e1320);
                                let _e1343 = min((1f / _e1332), (max((_e1335 - _e1339), 0f) / _e1337));
                                let _e1348 = (((0.5f - (_e1333 * _e1339)) / _e1332) - (0.5f * _e1343));
                                let _e1350 = local_5;
                                let _e1360 = (_e1320 + (((0.5f * _e1350) * (((_e1343 * _e1343) * 0.083333336f) + (_e1348 * _e1348))) * clamp((_e1343 * 64f), 0f, 1f)));
                                let _e1363 = max((_e1335 - abs(_e1360)), 0f);
                                if (_e1363 < _e1333) {
                                    phi_1579_ = ((_e1363 * _e1363) / (2f * _e1337));
                                } else {
                                    phi_1579_ = ((_e1363 - (0.5f * _e1333)) / _e1332);
                                }
                                let _e1372 = phi_1579_;
                                if (_e1360 < 0f) {
                                    phi_1585_ = (1f - _e1372);
                                } else {
                                    phi_1585_ = _e1372;
                                }
                                let _e1376 = phi_1585_;
                                phi_1586_ = _e1376;
                                break;
                            }
                        }
                        let _e1378 = phi_1586_;
                        phi_1587_ = _e1378;
                    } else {
                        phi_1587_ = _e1317;
                    }
                    let _e1380 = phi_1587_;
                    let _e1382 = max((_e1317 - _e1380), 0f);
                    let _e1388 = in_u002e_var_u002e_TEXCOORD5_1[3i];
                    let _e1392 = in_u002e_var_u002e_TEXCOORD6_1[2i];
                    phi_1909_ = ((vec4<f32>(_e109.x, _e109.y, _e109.z, 1f) * (_e1388 * _e1382)) + ((_e1180 * _e1392) * (_e1380 + (_e1382 * (1f - _e1388)))));
                } else {
                    if (_e113 == 14u) {
                        let _e1402 = clamp((_e104 * _e110.xy), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f));
                        switch i32(0u) {
                            default: {
                                if (_e117 == 1u) {
                                    let _e1405 = textureSampleLevel(g_tex1_, g_smp1_, _e1402, 0f);
                                    phi_1675_ = _e1405;
                                    break;
                                }
                                if (_e117 == 2u) {
                                    let _e1407 = textureSampleLevel(g_tex2_, g_smp2_, _e1402, 0f);
                                    phi_1675_ = _e1407;
                                    break;
                                }
                                if (_e117 == 3u) {
                                    let _e1409 = textureSampleLevel(g_tex3_, g_smp3_, _e1402, 0f);
                                    phi_1675_ = _e1409;
                                    break;
                                }
                                if (_e117 == 4u) {
                                    let _e1411 = textureSampleLevel(g_tex4_, g_smp4_, _e1402, 0f);
                                    phi_1675_ = _e1411;
                                    break;
                                }
                                if (_e117 == 5u) {
                                    let _e1413 = textureSampleLevel(g_tex5_, g_smp5_, _e1402, 0f);
                                    phi_1675_ = _e1413;
                                    break;
                                }
                                if (_e117 == 6u) {
                                    let _e1415 = textureSampleLevel(g_tex6_, g_smp6_, _e1402, 0f);
                                    phi_1675_ = _e1415;
                                    break;
                                }
                                if (_e117 == 7u) {
                                    let _e1417 = textureSampleLevel(g_tex7_, g_smp7_, _e1402, 0f);
                                    phi_1675_ = _e1417;
                                    break;
                                }
                                if (_e117 == 8u) {
                                    let _e1419 = textureSampleLevel(g_tex8_, g_smp8_, _e1402, 0f);
                                    phi_1675_ = _e1419;
                                    break;
                                }
                                let _e1420 = textureSampleLevel(g_tex0_, g_smp0_, _e1402, 0f);
                                phi_1675_ = _e1420;
                                break;
                            }
                        }
                        let _e1422 = phi_1675_;
                        let _e1424 = in_u002e_var_u002e_TEXCOORD6_1[3i];
                        let _e1426 = u32((_e1424 + 0.5f));
                        switch i32(0u) {
                            default: {
                                if (_e1426 == 1u) {
                                    let _e1429 = textureSampleLevel(g_tex1_, g_smp1_, _e1402, 0f);
                                    phi_1742_ = _e1429;
                                    break;
                                }
                                if (_e1426 == 2u) {
                                    let _e1431 = textureSampleLevel(g_tex2_, g_smp2_, _e1402, 0f);
                                    phi_1742_ = _e1431;
                                    break;
                                }
                                if (_e1426 == 3u) {
                                    let _e1433 = textureSampleLevel(g_tex3_, g_smp3_, _e1402, 0f);
                                    phi_1742_ = _e1433;
                                    break;
                                }
                                if (_e1426 == 4u) {
                                    let _e1435 = textureSampleLevel(g_tex4_, g_smp4_, _e1402, 0f);
                                    phi_1742_ = _e1435;
                                    break;
                                }
                                if (_e1426 == 5u) {
                                    let _e1437 = textureSampleLevel(g_tex5_, g_smp5_, _e1402, 0f);
                                    phi_1742_ = _e1437;
                                    break;
                                }
                                if (_e1426 == 6u) {
                                    let _e1439 = textureSampleLevel(g_tex6_, g_smp6_, _e1402, 0f);
                                    phi_1742_ = _e1439;
                                    break;
                                }
                                if (_e1426 == 7u) {
                                    let _e1441 = textureSampleLevel(g_tex7_, g_smp7_, _e1402, 0f);
                                    phi_1742_ = _e1441;
                                    break;
                                }
                                if (_e1426 == 8u) {
                                    let _e1443 = textureSampleLevel(g_tex8_, g_smp8_, _e1402, 0f);
                                    phi_1742_ = _e1443;
                                    break;
                                }
                                let _e1444 = textureSampleLevel(g_tex0_, g_smp0_, _e1402, 0f);
                                phi_1742_ = _e1444;
                                break;
                            }
                        }
                        let _e1446 = phi_1742_;
                        let _e1448 = in_u002e_var_u002e_TEXCOORD6_1[2i];
                        let _e1453 = in_u002e_var_u002e_TEXCOORD4_1[3i];
                        phi_1908_ = (mix(_e1422, _e1446, vec4(clamp(_e1448, 0f, 1f))) * _e1453);
                    } else {
                        switch i32(0u) {
                            default: {
                                if (_e726.x > 0f) {
                                    phi_1762_ = _e107.zy;
                                } else {
                                    phi_1762_ = _e107.wx;
                                }
                                let _e1463 = phi_1762_;
                                if (_e726.y > 0f) {
                                    phi_1770_ = _e1463.x;
                                } else {
                                    phi_1770_ = _e1463.y;
                                }
                                let _e1469 = phi_1770_;
                                let _e1473 = clamp(_e1469, 0f, min(_e723.x, _e723.y));
                                let _e1477 = ((abs(_e726) - _e723) + vec2(_e1473));
                                if (min(_e1477.x, _e1477.y) <= 0f) {
                                    phi_1835_ = vec4<f32>(1f, 0f, 0f, 0f);
                                    phi_1836_ = (max(_e1477.x, _e1477.y) - _e1473);
                                    break;
                                }
                                if (_e1473 == 0f) {
                                    phi_1835_ = vec4<f32>(1f, 0f, 0f, 0f);
                                    phi_1836_ = length(_e1477);
                                    break;
                                }
                                let _e1486 = max(_e1473, 1f);
                                if ((_e115 & 32u) != 0u) {
                                    let _e1490 = sqrt(length((_e1477 * _e1477)));
                                    if (_e1490 < 0.001f) {
                                        phi_1835_ = vec4<f32>(1f, 0f, 0f, 0f);
                                        phi_1836_ = (_e1490 - _e1473);
                                        break;
                                    }
                                    let _e1494 = (_e1477 / vec2(_e1490));
                                    let _e1496 = ((_e1494 * _e1494) * _e1494);
                                    let _e1498 = inverseSqrt(dot(_e1496, _e1496));
                                    let _e1509 = (_e1496 * _e1498);
                                    phi_1835_ = vec4<f32>(_e1509.x, _e1509.y, (((((3f / _e1486) * (((_e1494.x * _e1494.x) * _e1494.y) * _e1494.y)) * _e1498) * _e1498) * _e1498), 0f);
                                    phi_1836_ = ((_e1490 - _e1473) * _e1498);
                                    break;
                                }
                                let _e1515 = length(_e1477);
                                phi_1833_ = vec4<f32>(1f, 0f, 0f, 0f);
                                if (_e1515 > 0.00001f) {
                                    let _e1518 = (_e1477 / vec2(_e1515));
                                    phi_1833_ = vec4<f32>(_e1518.x, _e1518.y, (1f / _e1486), 0f);
                                }
                                let _e1523 = phi_1833_;
                                phi_1835_ = _e1523;
                                phi_1836_ = (_e1515 - _e1473);
                                break;
                            }
                        }
                        let _e1526 = phi_1835_;
                        let _e1528 = phi_1836_;
                        let _e1530 = in_u002e_var_u002e_TEXCOORD7_1[3i];
                        let _e1532 = (_e1528 / max(_e1530, 0.5f));
                        switch i32(0u) {
                            default: {
                                phi_1849_ = true;
                                if (_e1526.z != 0f) {
                                    phi_1849_ = (abs(_e1532) >= 0.75f);
                                }
                                let _e1539 = phi_1849_;
                                if _e1539 {
                                    phi_1903_ = clamp((0.5f - _e1532), 0f, 1f);
                                    break;
                                }
                                let _e1544 = max(_e1526.x, _e1526.y);
                                let _e1545 = min(_e1526.x, _e1526.y);
                                let _e1547 = (0.5f * (_e1544 + _e1545));
                                let _e1549 = max((_e1544 * _e1545), 0.00000001f);
                                let _e1551 = abs(_e1532);
                                let _e1555 = min((1f / _e1544), (max((_e1547 - _e1551), 0f) / _e1549));
                                let _e1560 = (((0.5f - (_e1545 * _e1551)) / _e1544) - (0.5f * _e1555));
                                let _e1570 = (_e1532 + (((0.5f * _e1526.z) * (((_e1555 * _e1555) * 0.083333336f) + (_e1560 * _e1560))) * clamp((_e1555 * 64f), 0f, 1f)));
                                let _e1573 = max((_e1547 - abs(_e1570)), 0f);
                                if (_e1573 < _e1545) {
                                    phi_1896_ = ((_e1573 * _e1573) / (2f * _e1549));
                                } else {
                                    phi_1896_ = ((_e1573 - (0.5f * _e1545)) / _e1544);
                                }
                                let _e1582 = phi_1896_;
                                if (_e1570 < 0f) {
                                    phi_1902_ = (1f - _e1582);
                                } else {
                                    phi_1902_ = _e1582;
                                }
                                let _e1586 = phi_1902_;
                                phi_1903_ = _e1586;
                                break;
                            }
                        }
                        let _e1588 = phi_1903_;
                        let _e1590 = in_u002e_var_u002e_TEXCOORD4_1[3i];
                        phi_1908_ = vec4<f32>(0f, 0f, 0f, (_e1588 * _e1590));
                    }
                    let _e1594 = phi_1908_;
                    phi_1909_ = _e1594;
                }
                let _e1596 = phi_1909_;
                phi_1910_ = _e1596;
            }
            let _e1598 = phi_1910_;
            let _e1599 = (_e1598 * _e719);
            phi_1918_ = false;
            if ((_e115 & 2147483648u) != 0u) {
                phi_1918_ = (_e1599.w > 0.00001f);
            }
            let _e1605 = phi_1918_;
            phi_1962_ = _e1599;
            if _e1605 {
                let _e1610 = clamp((_e1599.xyz / vec3(_e1599.w)), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                if (_e1610.x <= 0.0031308f) {
                    phi_1936_ = (_e1610.x * 12.92f);
                } else {
                    phi_1936_ = ((1.055f * pow(max(_e1610.x, 0f), 0.41666666f)) - 0.055f);
                }
                let _e1619 = phi_1936_;
                if (_e1610.y <= 0.0031308f) {
                    phi_1947_ = (_e1610.y * 12.92f);
                } else {
                    phi_1947_ = ((1.055f * pow(max(_e1610.y, 0f), 0.41666666f)) - 0.055f);
                }
                let _e1628 = phi_1947_;
                if (_e1610.z <= 0.0031308f) {
                    phi_1958_ = (_e1610.z * 12.92f);
                } else {
                    phi_1958_ = ((1.055f * pow(max(_e1610.z, 0f), 0.41666666f)) - 0.055f);
                }
                let _e1637 = phi_1958_;
                let _e1639 = (vec3<f32>(_e1619, _e1628, _e1637) * _e1599.w);
                phi_1962_ = vec4<f32>(_e1639.x, _e1639.y, _e1639.z, _e1599.w);
            }
            let _e1646 = phi_1962_;
            phi_1963_ = _e1646;
            break;
        }
    }
    let _e1648 = phi_1963_;
    out_u002e_var_u002e_SV_Target0_ = _e1648;
    return;
}

@fragment
fn ps_main(@location(0) in_u002e_var_u002e_TEXCOORD0_: vec2<f32>, @location(1) @interpolate(flat) in_u002e_var_u002e_TEXCOORD1_: vec4<f32>, @location(2) @interpolate(flat) in_u002e_var_u002e_TEXCOORD2_: vec4<f32>, @location(3) @interpolate(flat) in_u002e_var_u002e_TEXCOORD3_: vec4<f32>, @location(4) @interpolate(flat) in_u002e_var_u002e_TEXCOORD4_: vec4<f32>, @location(5) @interpolate(flat) in_u002e_var_u002e_TEXCOORD5_: vec4<f32>, @location(6) @interpolate(flat) in_u002e_var_u002e_TEXCOORD6_: vec4<f32>, @location(7) @interpolate(flat) in_u002e_var_u002e_TEXCOORD7_: vec4<f32>, @location(8) @interpolate(flat) in_u002e_var_u002e_TEXCOORD8_: vec4<u32>, @location(9) @interpolate(flat) in_u002e_var_u002e_TEXCOORD9_: vec2<u32>) -> @location(0) vec4<f32> {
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
