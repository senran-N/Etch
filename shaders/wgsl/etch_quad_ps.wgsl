// HLSL source SHA-256 68a887db8c6f4211a34aface6b9ace1298eb875bdf6435c00eb50ea6e7dac17a
struct ClipShapeGpu {
    bounds: vec4<f32>,
    radii: vec4<f32>,
    meta_: vec4<u32>,
    mask_params: vec4<f32>,
}

struct type_u002e_StructuredBuffer_u002e_ClipShapeGpu {
    member: array<ClipShapeGpu>,
}

struct GradientStop {
    rgba8_: u32,
    pos: f32,
    p0_: f32,
    p1_: f32,
}

struct type_u002e_StructuredBuffer_u002e_GradientStop {
    member: array<GradientStop>,
}

@group(2) @binding(0)
var g_mask_tex: texture_2d<f32>;
@group(2) @binding(1)
var g_mask_smp: sampler;
@group(2) @binding(2)
var<storage> g_clip_shapes: type_u002e_StructuredBuffer_u002e_ClipShapeGpu;
@group(2) @binding(3)
var<storage> g_grad_stops: type_u002e_StructuredBuffer_u002e_GradientStop;
var<private> in_u002e_var_u002e_TEXCOORD0_1: vec2<f32>;
var<private> in_u002e_var_u002e_TEXCOORD1_1: vec4<f32>;
var<private> in_u002e_var_u002e_TEXCOORD2_1: vec4<f32>;
var<private> in_u002e_var_u002e_TEXCOORD3_1: vec4<f32>;
var<private> in_u002e_var_u002e_TEXCOORD4_1: vec4<f32>;
var<private> in_u002e_var_u002e_TEXCOORD5_1: vec4<f32>;
var<private> in_u002e_var_u002e_TEXCOORD6_1: vec4<f32>;
var<private> in_u002e_var_u002e_TEXCOORD7_1: vec4<f32>;
var<private> in_u002e_var_u002e_TEXCOORD8_1: vec4<u32>;
var<private> in_u002e_var_u002e_TEXCOORD9_1: vec2<f32>;
var<private> in_u002e_var_u002e_TEXCOORD10_1: vec4<u32>;
var<private> out_u002e_var_u002e_SV_Target0_: vec4<f32>;

fn ps_main_1() {
    var phi_227_: vec2<f32>;
    var phi_267_: f32;
    var phi_271_: f32;
    var phi_272_: f32;
    var phi_273_: f32;
    var phi_279_: u32;
    var phi_282_: f32;
    var phi_284_: u32;
    var phi_295_: f32;
    var phi_296_: u32;
    var local: u32;
    var local_1: u32;
    var local_2: u32;
    var local_3: u32;
    var phi_320_: f32;
    var phi_331_: f32;
    var phi_342_: f32;
    var phi_368_: f32;
    var phi_379_: f32;
    var phi_390_: f32;
    var local_4: f32;
    var local_5: f32;
    var local_6: f32;
    var phi_403_: f32;
    var phi_461_: vec4<f32>;
    var phi_475_: vec2<f32>;
    var phi_501_: vec4<f32>;
    var phi_502_: vec4<f32>;
    var phi_503_: bool;
    var phi_504_: vec4<f32>;
    var phi_505_: bool;
    var phi_523_: f32;
    var phi_534_: f32;
    var phi_545_: f32;
    var phi_563_: f32;
    var phi_574_: f32;
    var phi_585_: f32;
    var phi_587_: vec4<f32>;
    var phi_618_: vec4<f32>;
    var phi_635_: f32;
    var phi_646_: f32;
    var phi_657_: f32;
    var phi_660_: vec4<f32>;
    var phi_681_: bool;
    var phi_697_: vec2<f32>;
    var phi_705_: f32;
    var phi_768_: vec4<f32>;
    var phi_770_: vec4<f32>;
    var phi_771_: f32;
    var phi_780_: bool;
    var phi_827_: f32;
    var phi_833_: f32;
    var phi_834_: f32;
    var phi_842_: f32;
    var phi_844_: f32;
    var phi_847_: f32;
    var phi_849_: u32;
    var phi_887_: vec2<f32>;
    var phi_895_: f32;
    var phi_958_: vec4<f32>;
    var phi_960_: vec4<f32>;
    var phi_961_: f32;
    var phi_970_: bool;
    var phi_1017_: f32;
    var phi_1023_: f32;
    var phi_1024_: f32;
    var phi_1028_: f32;
    var phi_1099_: f32;
    var phi_1111_: f32;
    var phi_1121_: f32;
    var phi_1133_: f32;
    var phi_1221_: f32;
    var phi_1247_: f32;
    var phi_1261_: f32;
    var phi_1262_: f32;
    var phi_1266_: f32;
    var phi_845_: f32;
    var phi_848_: f32;
    var local_7: f32;
    var local_8: f32;
    var phi_1322_: vec2<f32>;
    var phi_1329_: f32;
    var phi_1392_: vec4<f32>;
    var phi_1394_: vec4<f32>;
    var phi_1395_: f32;
    var phi_1404_: bool;
    var phi_1451_: f32;
    var phi_1457_: f32;
    var phi_1458_: f32;
    var phi_1467_: bool;
    var local_9: f32;
    var local_10: f32;
    var local_11: f32;
    var local_12: f32;
    var phi_1479_: f32;
    var phi_1487_: f32;
    var phi_1495_: f32;
    var phi_1503_: f32;
    var phi_1515_: vec2<f32>;
    var phi_1523_: f32;
    var phi_1585_: vec4<f32>;
    var phi_1587_: vec4<f32>;
    var phi_1588_: f32;
    var phi_1600_: bool;
    var phi_1647_: f32;
    var phi_1653_: f32;
    var phi_1654_: f32;
    var phi_1681_: f32;
    var phi_1686_: f32;
    var phi_1703_: vec2<f32>;
    var phi_1710_: f32;
    var phi_1773_: vec4<f32>;
    var phi_1775_: vec4<f32>;
    var phi_1776_: f32;
    var phi_1788_: bool;
    var phi_1835_: f32;
    var phi_1841_: f32;
    var phi_1842_: f32;
    var phi_1867_: f32;
    var local_13: f32;
    var phi_1894_: f32;
    var local_14: f32;
    var phi_1919_: f32;
    var phi_1923_: f32;
    var phi_1938_: bool;
    var phi_1952_: vec2<f32>;
    var phi_1960_: f32;
    var phi_2022_: vec4<f32>;
    var phi_2024_: vec4<f32>;
    var phi_2025_: f32;
    var phi_2034_: bool;
    var phi_2081_: f32;
    var phi_2087_: f32;
    var phi_2088_: f32;
    var phi_2096_: f32;
    var phi_2097_: f32;
    var phi_2106_: vec4<f32>;
    var phi_2117_: vec2<f32>;
    var phi_2124_: f32;
    var phi_2187_: vec4<f32>;
    var phi_2189_: vec4<f32>;
    var phi_2190_: f32;
    var phi_2221_: vec2<f32>;
    var phi_2261_: f32;
    var phi_2265_: f32;
    var phi_2266_: f32;
    var phi_2267_: f32;
    var phi_2273_: u32;
    var phi_2276_: f32;
    var phi_2278_: u32;
    var phi_2289_: f32;
    var phi_2290_: u32;
    var local_15: u32;
    var local_16: u32;
    var local_17: u32;
    var local_18: u32;
    var phi_2314_: f32;
    var phi_2325_: f32;
    var phi_2336_: f32;
    var phi_2362_: f32;
    var phi_2373_: f32;
    var phi_2384_: f32;
    var local_19: f32;
    var local_20: f32;
    var local_21: f32;
    var phi_2397_: f32;
    var phi_2455_: vec4<f32>;
    var phi_2469_: vec2<f32>;
    var phi_2495_: vec4<f32>;
    var phi_2496_: vec4<f32>;
    var phi_2497_: bool;
    var phi_2498_: vec4<f32>;
    var phi_2499_: bool;
    var phi_2517_: f32;
    var phi_2528_: f32;
    var phi_2539_: f32;
    var phi_2557_: f32;
    var phi_2568_: f32;
    var phi_2579_: f32;
    var phi_2582_: vec4<f32>;
    var phi_2598_: bool;
    var phi_2645_: f32;
    var phi_2651_: f32;
    var phi_2652_: f32;
    var local_22: bool;
    var phi_2665_: bool;
    var local_23: f32;
    var phi_2712_: f32;
    var phi_2718_: f32;
    var phi_2719_: f32;
    var phi_2720_: f32;
    var phi_2742_: vec4<f32>;
    var phi_2750_: bool;
    var phi_2768_: f32;
    var phi_2779_: f32;
    var phi_2790_: f32;
    var phi_2794_: vec4<f32>;
    var phi_2795_: vec4<f32>;
    var local_24: f32;
    var local_25: u32;
    var local_26: f32;
    var local_27: f32;
    var local_28: u32;
    var local_29: f32;
    var local_30: u32;

    let _e136 = in_u002e_var_u002e_TEXCOORD0_1;
    let _e137 = in_u002e_var_u002e_TEXCOORD1_1;
    let _e138 = in_u002e_var_u002e_TEXCOORD2_1;
    let _e139 = in_u002e_var_u002e_TEXCOORD3_1;
    let _e140 = in_u002e_var_u002e_TEXCOORD4_1;
    let _e141 = in_u002e_var_u002e_TEXCOORD5_1;
    let _e142 = in_u002e_var_u002e_TEXCOORD6_1;
    let _e143 = in_u002e_var_u002e_TEXCOORD7_1;
    switch i32(0u) {
        default: {
            let _e146 = in_u002e_var_u002e_TEXCOORD8_1[0i];
            let _e148 = in_u002e_var_u002e_TEXCOORD8_1[1i];
            let _e150 = max(_e137.zw, vec2<f32>(0.0001f, 0.0001f));
            let _e151 = (_e150 * 0.5f);
            let _e154 = (_e136 - (_e137.xy + _e151));
            if ((_e148 & 536870912u) != 0u) {
                let _e158 = ((_e154 + _e151) / _e150);
                if ((_e148 & 3u) == 3u) {
                    let _e162 = in_u002e_var_u002e_TEXCOORD10_1[0i];
                    let _e163 = (_e162 & 65535u);
                    let _e170 = ((_e162 >> u32(20u)) & 3u);
                    if (_e170 == 1u) {
                        let _e176 = _e143.xy;
                        let _e177 = length(_e176);
                        if (_e177 > 0.0001f) {
                            phi_227_ = (_e176 / vec2(_e177));
                        } else {
                            phi_227_ = vec2<f32>(0f, 1f);
                        }
                        let _e182 = phi_227_;
                        phi_273_ = clamp((0.5f + (dot((_e158 - vec2<f32>(0.5f, 0.5f)), _e182) / (2f * max((0.5f * (abs(_e182.x) + abs(_e182.y))), 0.0001f)))), 0f, 1f);
                    } else {
                        if (_e170 == 2u) {
                            phi_272_ = clamp(length(((_e158 - _e143.xy) * 2f)), 0f, 1f);
                        } else {
                            phi_271_ = 0f;
                            if (_e170 == 3u) {
                                let _e204 = (_e158 - _e143.xy);
                                let _e208 = g_grad_stops.member[_e163].p0_;
                                if ((abs(_e204.x) + abs(_e204.y)) > 0.000001f) {
                                    phi_267_ = atan2(_e204.y, _e204.x);
                                } else {
                                    phi_267_ = 0f;
                                }
                                let _e217 = phi_267_;
                                phi_271_ = fract(((_e217 - _e208) * 0.15915494f));
                            }
                            let _e222 = phi_271_;
                            phi_272_ = _e222;
                        }
                        let _e224 = phi_272_;
                        phi_273_ = _e224;
                    }
                    let _e226 = phi_273_;
                    let _e230 = g_grad_stops.member[_e163].rgba8_;
                    let _e234 = g_grad_stops.member[_e163].pos;
                    phi_279_ = 1u;
                    phi_282_ = _e234;
                    phi_284_ = _e230;
                    loop {
                        let _e236 = phi_279_;
                        let _e238 = phi_282_;
                        let _e240 = phi_284_;
                        phi_295_ = _e238;
                        phi_296_ = _e240;
                        local = _e240;
                        local_1 = _e240;
                        local_2 = _e240;
                        local_3 = _e240;
                        local_4 = _e238;
                        local_5 = _e238;
                        local_6 = _e238;
                        if (_e236 < clamp(((_e162 >> u32(16u)) & 15u), 2u, 8u)) {
                            let _e242 = (_e163 + _e236);
                            let _e246 = g_grad_stops.member[_e242].rgba8_;
                            let _e250 = g_grad_stops.member[_e242].pos;
                            local_24 = _e250;
                            local_25 = _e246;
                            if (_e226 < _e250) {
                                phi_295_ = _e250;
                                phi_296_ = _e246;
                                break;
                            }
                            continue;
                        } else {
                            break;
                        }
                        continuing {
                            phi_279_ = (_e236 + 1u);
                            let _e2587 = local_24;
                            phi_282_ = _e2587;
                            let _e2590 = local_25;
                            phi_284_ = _e2590;
                        }
                    }
                    let _e254 = phi_295_;
                    let _e256 = phi_296_;
                    let _e258 = local;
                    let _e262 = local_1;
                    let _e268 = local_2;
                    let _e274 = local_3;
                    let _e280 = (vec4<f32>(f32((_e258 & 255u)), f32(((_e262 >> u32(8u)) & 255u)), f32(((_e268 >> u32(16u)) & 255u)), f32(((_e274 >> u32(24u)) & 255u))) * 0.003921569f);
                    if (_e280.x <= 0.04045f) {
                        phi_320_ = (_e280.x * 0.07739938f);
                    } else {
                        phi_320_ = pow(max(((_e280.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e289 = phi_320_;
                    if (_e280.y <= 0.04045f) {
                        phi_331_ = (_e280.y * 0.07739938f);
                    } else {
                        phi_331_ = pow(max(((_e280.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e298 = phi_331_;
                    if (_e280.z <= 0.04045f) {
                        phi_342_ = (_e280.z * 0.07739938f);
                    } else {
                        phi_342_ = pow(max(((_e280.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e307 = phi_342_;
                    let _e309 = vec4<f32>(_e289, _e298, _e307, _e280.w);
                    let _e325 = (vec4<f32>(f32((_e256 & 255u)), f32(((_e256 >> u32(8u)) & 255u)), f32(((_e256 >> u32(16u)) & 255u)), f32(((_e256 >> u32(24u)) & 255u))) * 0.003921569f);
                    if (_e325.x <= 0.04045f) {
                        phi_368_ = (_e325.x * 0.07739938f);
                    } else {
                        phi_368_ = pow(max(((_e325.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e334 = phi_368_;
                    if (_e325.y <= 0.04045f) {
                        phi_379_ = (_e325.y * 0.07739938f);
                    } else {
                        phi_379_ = pow(max(((_e325.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e343 = phi_379_;
                    if (_e325.z <= 0.04045f) {
                        phi_390_ = (_e325.z * 0.07739938f);
                    } else {
                        phi_390_ = pow(max(((_e325.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e352 = phi_390_;
                    let _e354 = vec4<f32>(_e334, _e343, _e352, _e325.w);
                    let _e356 = local_4;
                    let _e357 = (_e254 - _e356);
                    if (_e357 > 0.000001f) {
                        let _e360 = local_5;
                        phi_403_ = clamp(((_e226 - _e360) / _e357), 0f, 1f);
                    } else {
                        let _e365 = local_6;
                        phi_403_ = select(1f, 0f, (_e226 < _e365));
                    }
                    let _e369 = phi_403_;
                    if (((_e162 >> u32(22u)) & 1u) != 0u) {
                        let _e370 = _e309.xyz;
                        let _e376 = pow(max(vec3<f32>(dot(_e370, vec3<f32>(0.41222146f, 0.53633255f, 0.051445995f)), dot(_e370, vec3<f32>(0.2119035f, 0.6806995f, 0.10739696f)), dot(_e370, vec3<f32>(0.08830246f, 0.28171885f, 0.6299787f))), vec3<f32>(0f, 0f, 0f)), vec3<f32>(0.33333334f, 0.33333334f, 0.33333334f));
                        let _e381 = _e354.xyz;
                        let _e387 = pow(max(vec3<f32>(dot(_e381, vec3<f32>(0.41222146f, 0.53633255f, 0.051445995f)), dot(_e381, vec3<f32>(0.2119035f, 0.6806995f, 0.10739696f)), dot(_e381, vec3<f32>(0.08830246f, 0.28171885f, 0.6299787f))), vec3<f32>(0f, 0f, 0f)), vec3<f32>(0.33333334f, 0.33333334f, 0.33333334f));
                        let _e393 = mix(vec3<f32>(dot(_e376, vec3<f32>(0.21045426f, 0.7936178f, -0.004072047f)), dot(_e376, vec3<f32>(1.9779985f, -2.4285922f, 0.4505937f)), dot(_e376, vec3<f32>(0.025904037f, 0.78277177f, -0.80867577f))), vec3<f32>(dot(_e387, vec3<f32>(0.21045426f, 0.7936178f, -0.004072047f)), dot(_e387, vec3<f32>(1.9779985f, -2.4285922f, 0.4505937f)), dot(_e387, vec3<f32>(0.025904037f, 0.78277177f, -0.80867577f))), vec3(_e369));
                        let _e409 = vec3<f32>(((_e393.x + (0.39633778f * _e393.y)) + (0.21580376f * _e393.z)), ((_e393.x - (0.105561346f * _e393.y)) - (0.06385417f * _e393.z)), ((_e393.x - (0.08948418f * _e393.y)) - (1.2914855f * _e393.z)));
                        let _e411 = ((_e409 * _e409) * _e409);
                        let _e416 = clamp(vec3<f32>(dot(_e411, vec3<f32>(4.0767417f, -3.3077116f, 0.23096994f)), dot(_e411, vec3<f32>(-1.268438f, 2.6097574f, -0.34131938f)), dot(_e411, vec3<f32>(-0.0041960864f, -0.7034186f, 1.7076147f))), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                        phi_461_ = vec4<f32>(_e416.x, _e416.y, _e416.z, mix(_e280.w, _e325.w, _e369));
                    } else {
                        phi_461_ = mix(_e309, _e354, vec4(_e369));
                    }
                    let _e425 = phi_461_;
                    phi_504_ = _e425;
                    phi_505_ = true;
                } else {
                    if ((_e148 & 1u) != 0u) {
                        let _e428 = _e143.xy;
                        let _e429 = length(_e428);
                        if (_e429 > 0.0001f) {
                            phi_475_ = (_e428 / vec2(_e429));
                        } else {
                            phi_475_ = vec2<f32>(0f, 1f);
                        }
                        let _e434 = phi_475_;
                        phi_502_ = mix(_e140, _e141, vec4(clamp((0.5f + (dot((_e158 - vec2<f32>(0.5f, 0.5f)), _e434) / (2f * max((0.5f * (abs(_e434.x) + abs(_e434.y))), 0.0001f)))), 0f, 1f)));
                        phi_503_ = true;
                    } else {
                        let _e451 = ((_e148 & 2u) != 0u);
                        phi_501_ = _e140;
                        if _e451 {
                            phi_501_ = mix(_e140, _e141, vec4(clamp(length(((_e158 - vec2<f32>(0.5f, 0.5f)) * 2f)), 0f, 1f)));
                        }
                        let _e459 = phi_501_;
                        phi_502_ = _e459;
                        phi_503_ = _e451;
                    }
                    let _e461 = phi_502_;
                    let _e463 = phi_503_;
                    phi_504_ = _e461;
                    phi_505_ = _e463;
                }
                let _e465 = phi_504_;
                let _e467 = phi_505_;
                phi_587_ = _e465;
                if _e467 {
                    let _e472 = clamp(_e465, vec4<f32>(0f, 0f, 0f, 0f), vec4<f32>(1f, 1f, 1f, 1f));
                    if (_e472.x <= 0.0031308f) {
                        phi_523_ = (_e472.x * 12.92f);
                    } else {
                        phi_523_ = ((1.055f * pow(max(_e472.x, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e481 = phi_523_;
                    if (_e472.y <= 0.0031308f) {
                        phi_534_ = (_e472.y * 12.92f);
                    } else {
                        phi_534_ = ((1.055f * pow(max(_e472.y, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e490 = phi_534_;
                    if (_e472.z <= 0.0031308f) {
                        phi_545_ = (_e472.z * 12.92f);
                    } else {
                        phi_545_ = ((1.055f * pow(max(_e472.z, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e499 = phi_545_;
                    let _e506 = clamp((vec4<f32>(_e481, _e490, _e499, f32()).xyz + vec3(((fract((52.982918f * fract(dot(_e136, vec2<f32>(0.06711056f, 0.00583715f))))) - 0.5f) * 0.003921569f))), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                    if (_e506.x <= 0.04045f) {
                        phi_563_ = (_e506.x * 0.07739938f);
                    } else {
                        phi_563_ = pow(max(((_e506.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e515 = phi_563_;
                    if (_e506.y <= 0.04045f) {
                        phi_574_ = (_e506.y * 0.07739938f);
                    } else {
                        phi_574_ = pow(max(((_e506.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e524 = phi_574_;
                    if (_e506.z <= 0.04045f) {
                        phi_585_ = (_e506.z * 0.07739938f);
                    } else {
                        phi_585_ = pow(max(((_e506.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e533 = phi_585_;
                    phi_587_ = vec4<f32>(_e515, _e524, _e533, f32());
                }
                let _e536 = phi_587_;
                let _e538 = in_u002e_var_u002e_TEXCOORD7_1[2i];
                let _e542 = vec4<f32>(_e536.x, _e536.y, _e536.z, 1f);
                phi_618_ = _e542;
                if (_e538 > 0f) {
                    let _e545 = (abs(_e154) - _e151);
                    let _e558 = in_u002e_var_u002e_TEXCOORD6_1[3i];
                    let _e560 = (vec4<f32>(_e142.x, _e142.y, _e142.z, 1f) * (_e558 * (1f - clamp((0.5f - (max(_e545.x, _e545.y) + _e538)), 0f, 1f))));
                    phi_618_ = (_e560 + (_e542 * (1f - _e560.w)));
                }
                let _e566 = phi_618_;
                phi_660_ = _e566;
                if ((_e148 & 2147483648u) != 0u) {
                    let _e570 = clamp(_e566.xyz, vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                    if (_e570.x <= 0.0031308f) {
                        phi_635_ = (_e570.x * 12.92f);
                    } else {
                        phi_635_ = ((1.055f * pow(max(_e570.x, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e579 = phi_635_;
                    if (_e570.y <= 0.0031308f) {
                        phi_646_ = (_e570.y * 12.92f);
                    } else {
                        phi_646_ = ((1.055f * pow(max(_e570.y, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e588 = phi_646_;
                    if (_e570.z <= 0.0031308f) {
                        phi_657_ = (_e570.z * 12.92f);
                    } else {
                        phi_657_ = ((1.055f * pow(max(_e570.z, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e597 = phi_657_;
                    let _e598 = vec3<f32>(_e579, _e588, _e597);
                    phi_660_ = vec4<f32>(_e598.x, _e598.y, _e598.z, _e566.w);
                }
                let _e605 = phi_660_;
                phi_2795_ = _e605;
                break;
            }
            let _e607 = in_u002e_var_u002e_TEXCOORD8_1[3i];
            let _e608 = bitcast<f32>(_e607);
            let _e612 = in_u002e_var_u002e_TEXCOORD8_1[2i];
            let _e613 = _e138.zw;
            let _e614 = _e138.xy;
            let _e617 = (max((_e613 - _e614), vec2<f32>(0f, 0f)) * 0.5f);
            let _e620 = (_e136 - ((_e614 + _e613) * 0.5f));
            phi_681_ = false;
            if ((_e148 & 4u) != 0u) {
                phi_681_ = (_e608 != 0f);
            }
            let _e623 = phi_681_;
            if _e623 {
                let _e625 = vec4(abs(_e608));
                switch i32(0u) {
                    default: {
                        if (_e620.x > 0f) {
                            phi_697_ = _e625.zy;
                        } else {
                            phi_697_ = _e625.wx;
                        }
                        let _e633 = phi_697_;
                        if (_e620.y > 0f) {
                            phi_705_ = _e633.x;
                        } else {
                            phi_705_ = _e633.y;
                        }
                        let _e639 = phi_705_;
                        let _e643 = clamp(_e639, 0f, min(_e617.x, _e617.y));
                        let _e647 = ((abs(_e620) - _e617) + vec2(_e643));
                        if (min(_e647.x, _e647.y) <= 0f) {
                            phi_770_ = vec4<f32>(1f, 0f, 0f, 0f);
                            phi_771_ = (max(_e647.x, _e647.y) - _e643);
                            break;
                        }
                        if (_e643 == 0f) {
                            phi_770_ = vec4<f32>(1f, 0f, 0f, 0f);
                            phi_771_ = length(_e647);
                            break;
                        }
                        let _e656 = max(_e643, 1f);
                        if (_e608 < 0f) {
                            let _e660 = sqrt(length((_e647 * _e647)));
                            if (_e660 < 0.001f) {
                                phi_770_ = vec4<f32>(1f, 0f, 0f, 0f);
                                phi_771_ = (_e660 - _e643);
                                break;
                            }
                            let _e664 = (_e647 / vec2(_e660));
                            let _e666 = ((_e664 * _e664) * _e664);
                            let _e668 = inverseSqrt(dot(_e666, _e666));
                            let _e679 = (_e666 * _e668);
                            phi_770_ = vec4<f32>(_e679.x, _e679.y, (((((3f / _e656) * (((_e664.x * _e664.x) * _e664.y) * _e664.y)) * _e668) * _e668) * _e668), 0f);
                            phi_771_ = ((_e660 - _e643) * _e668);
                            break;
                        }
                        let _e685 = length(_e647);
                        phi_768_ = vec4<f32>(1f, 0f, 0f, 0f);
                        if (_e685 > 0.00001f) {
                            let _e688 = (_e647 / vec2(_e685));
                            phi_768_ = vec4<f32>(_e688.x, _e688.y, (1f / _e656), 0f);
                        }
                        let _e693 = phi_768_;
                        phi_770_ = _e693;
                        phi_771_ = (_e685 - _e643);
                        break;
                    }
                }
                let _e696 = phi_770_;
                let _e698 = phi_771_;
                switch i32(0u) {
                    default: {
                        phi_780_ = true;
                        if (_e696.z != 0f) {
                            phi_780_ = (abs(_e698) >= 0.75f);
                        }
                        let _e705 = phi_780_;
                        if _e705 {
                            phi_834_ = clamp((0.5f - _e698), 0f, 1f);
                            break;
                        }
                        let _e710 = max(_e696.x, _e696.y);
                        let _e711 = min(_e696.x, _e696.y);
                        let _e713 = (0.5f * (_e710 + _e711));
                        let _e715 = max((_e710 * _e711), 0.00000001f);
                        let _e717 = abs(_e698);
                        let _e721 = min((1f / _e710), (max((_e713 - _e717), 0f) / _e715));
                        let _e726 = (((0.5f - (_e711 * _e717)) / _e710) - (0.5f * _e721));
                        let _e736 = (_e698 + (((0.5f * _e696.z) * (((_e721 * _e721) * 0.083333336f) + (_e726 * _e726))) * clamp((_e721 * 64f), 0f, 1f)));
                        let _e739 = max((_e713 - abs(_e736)), 0f);
                        if (_e739 < _e711) {
                            phi_827_ = ((_e739 * _e739) / (2f * _e715));
                        } else {
                            phi_827_ = ((_e739 - (0.5f * _e711)) / _e710);
                        }
                        let _e748 = phi_827_;
                        if (_e736 < 0f) {
                            phi_833_ = (1f - _e748);
                        } else {
                            phi_833_ = _e748;
                        }
                        let _e752 = phi_833_;
                        phi_834_ = _e752;
                        break;
                    }
                }
                let _e754 = phi_834_;
                phi_842_ = _e754;
            } else {
                let _e756 = (abs(_e620) - _e617);
                phi_842_ = clamp((0.5f - max(_e756.x, _e756.y)), 0f, 1f);
            }
            let _e763 = phi_842_;
            phi_844_ = 1f;
            phi_847_ = _e763;
            phi_849_ = _e612;
            loop {
                let _e765 = phi_844_;
                let _e767 = phi_847_;
                let _e769 = phi_849_;
                local_7 = _e767;
                local_8 = _e765;
                if (_e769 != 0u) {
                    let _e774 = g_clip_shapes.member[_e769].bounds;
                    let _e778 = g_clip_shapes.member[_e769].radii;
                    let _e782 = g_clip_shapes.member[_e769].meta_;
                    let _e786 = g_clip_shapes.member[_e769].mask_params;
                    let _e790 = ((_e782.y >> u32(1u)) & 7u);
                    let _e792 = ((_e782.y & 16u) != 0u);
                    if (_e790 == 0u) {
                        let _e795 = (_e774.zw * 0.5f);
                        let _e798 = ((_e136 - _e774.xy) - _e795);
                        switch i32(0u) {
                            default: {
                                if (_e798.x > 0f) {
                                    phi_887_ = _e778.zy;
                                } else {
                                    phi_887_ = _e778.wx;
                                }
                                let _e807 = phi_887_;
                                if (_e798.y > 0f) {
                                    phi_895_ = _e807.x;
                                } else {
                                    phi_895_ = _e807.y;
                                }
                                let _e813 = phi_895_;
                                let _e817 = clamp(_e813, 0f, min(_e795.x, _e795.y));
                                let _e821 = ((abs(_e798) - _e795) + vec2(_e817));
                                if (min(_e821.x, _e821.y) <= 0f) {
                                    phi_960_ = vec4<f32>(1f, 0f, 0f, 0f);
                                    phi_961_ = (max(_e821.x, _e821.y) - _e817);
                                    break;
                                }
                                if (_e817 == 0f) {
                                    phi_960_ = vec4<f32>(1f, 0f, 0f, 0f);
                                    phi_961_ = length(_e821);
                                    break;
                                }
                                let _e830 = max(_e817, 1f);
                                if ((_e782.y & 1u) != 0u) {
                                    let _e834 = sqrt(length((_e821 * _e821)));
                                    if (_e834 < 0.001f) {
                                        phi_960_ = vec4<f32>(1f, 0f, 0f, 0f);
                                        phi_961_ = (_e834 - _e817);
                                        break;
                                    }
                                    let _e838 = (_e821 / vec2(_e834));
                                    let _e840 = ((_e838 * _e838) * _e838);
                                    let _e842 = inverseSqrt(dot(_e840, _e840));
                                    let _e853 = (_e840 * _e842);
                                    phi_960_ = vec4<f32>(_e853.x, _e853.y, (((((3f / _e830) * (((_e838.x * _e838.x) * _e838.y) * _e838.y)) * _e842) * _e842) * _e842), 0f);
                                    phi_961_ = ((_e834 - _e817) * _e842);
                                    break;
                                }
                                let _e859 = length(_e821);
                                phi_958_ = vec4<f32>(1f, 0f, 0f, 0f);
                                if (_e859 > 0.00001f) {
                                    let _e862 = (_e821 / vec2(_e859));
                                    phi_958_ = vec4<f32>(_e862.x, _e862.y, (1f / _e830), 0f);
                                }
                                let _e867 = phi_958_;
                                phi_960_ = _e867;
                                phi_961_ = (_e859 - _e817);
                                break;
                            }
                        }
                        let _e870 = phi_960_;
                        let _e872 = phi_961_;
                        switch i32(0u) {
                            default: {
                                phi_970_ = true;
                                if (_e870.z != 0f) {
                                    phi_970_ = (abs(_e872) >= 0.75f);
                                }
                                let _e879 = phi_970_;
                                if _e879 {
                                    phi_1024_ = clamp((0.5f - _e872), 0f, 1f);
                                    break;
                                }
                                let _e884 = max(_e870.x, _e870.y);
                                let _e885 = min(_e870.x, _e870.y);
                                let _e887 = (0.5f * (_e884 + _e885));
                                let _e889 = max((_e884 * _e885), 0.00000001f);
                                let _e891 = abs(_e872);
                                let _e895 = min((1f / _e884), (max((_e887 - _e891), 0f) / _e889));
                                let _e900 = (((0.5f - (_e885 * _e891)) / _e884) - (0.5f * _e895));
                                let _e910 = (_e872 + (((0.5f * _e870.z) * (((_e895 * _e895) * 0.083333336f) + (_e900 * _e900))) * clamp((_e895 * 64f), 0f, 1f)));
                                let _e913 = max((_e887 - abs(_e910)), 0f);
                                if (_e913 < _e885) {
                                    phi_1017_ = ((_e913 * _e913) / (2f * _e889));
                                } else {
                                    phi_1017_ = ((_e913 - (0.5f * _e885)) / _e884);
                                }
                                let _e922 = phi_1017_;
                                if (_e910 < 0f) {
                                    phi_1023_ = (1f - _e922);
                                } else {
                                    phi_1023_ = _e922;
                                }
                                let _e926 = phi_1023_;
                                phi_1024_ = _e926;
                                break;
                            }
                        }
                        let _e928 = phi_1024_;
                        phi_1028_ = _e928;
                        if _e792 {
                            phi_1028_ = (1f - _e928);
                        }
                        let _e931 = phi_1028_;
                        let _e949 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e782.z & 65535u)).x), ((((_e782.z & 32768u) << u32(16u)) | 2139095040u) | ((_e782.z & 1023u) << u32(13u))), ((_e782.z & 32767u) > 31744u)));
                        let _e951 = (_e782.z >> u32(16u));
                        let _e967 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e951 & 65535u)).x), ((((_e951 & 32768u) << u32(16u)) | 2139095040u) | ((_e951 & 1023u) << u32(13u))), ((_e951 & 32767u) > 31744u)));
                        let _e984 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e782.w & 65535u)).x), ((((_e782.w & 32768u) << u32(16u)) | 2139095040u) | ((_e782.w & 1023u) << u32(13u))), ((_e782.w & 32767u) > 31744u)));
                        let _e986 = (_e782.w >> u32(16u));
                        let _e1002 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e986 & 65535u)).x), ((((_e986 & 32768u) << u32(16u)) | 2139095040u) | ((_e986 & 1023u) << u32(13u))), ((_e986 & 32767u) > 31744u)));
                        phi_1099_ = _e765;
                        if (_e949 > 0f) {
                            let _e1005 = in_u002e_var_u002e_TEXCOORD0_1[1i];
                            phi_1099_ = (_e765 * smoothstep(0f, _e949, (_e1005 - _e774.y)));
                        }
                        let _e1011 = phi_1099_;
                        phi_1111_ = _e1011;
                        if (_e967 > 0f) {
                            let _e1017 = in_u002e_var_u002e_TEXCOORD0_1[1i];
                            phi_1111_ = (_e1011 * smoothstep(0f, _e967, ((_e774.y + _e774.w) - _e1017)));
                        }
                        let _e1022 = phi_1111_;
                        phi_1121_ = _e1022;
                        if (_e984 > 0f) {
                            let _e1025 = in_u002e_var_u002e_TEXCOORD0_1[0i];
                            phi_1121_ = (_e1022 * smoothstep(0f, _e984, (_e1025 - _e774.x)));
                        }
                        let _e1031 = phi_1121_;
                        phi_1133_ = _e1031;
                        if (_e1002 > 0f) {
                            let _e1037 = in_u002e_var_u002e_TEXCOORD0_1[0i];
                            phi_1133_ = (_e1031 * smoothstep(0f, _e1002, ((_e774.x + _e774.z) - _e1037)));
                        }
                        let _e1042 = phi_1133_;
                        phi_845_ = _e1042;
                        phi_848_ = min(_e767, _e931);
                    } else {
                        let _e1061 = (_e782.z >> u32(16u));
                        let _e1094 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e782.w & 65535u)).x), ((((_e782.w & 32768u) << u32(16u)) | 2139095040u) | ((_e782.w & 1023u) << u32(13u))), ((_e782.w & 32767u) > 31744u)));
                        let _e1096 = (_e782.w >> u32(16u));
                        let _e1112 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e1096 & 65535u)).x), ((((_e1096 & 32768u) << u32(16u)) | 2139095040u) | ((_e1096 & 1023u) << u32(13u))), ((_e1096 & 32767u) > 31744u)));
                        if (_e790 == 1u) {
                            let _e1120 = clamp(((dot(_e136, _e786.xy) - _e786.z) * _e786.w), 0f, 1f);
                            switch i32(0u) {
                                default: {
                                    let _e1122 = (_e1112 - _e1094);
                                    if (abs(_e1122) > 0.00001f) {
                                        let _e1127 = clamp(((_e1120 - _e1094) / _e1122), 0f, 1f);
                                        phi_1221_ = ((_e1127 * _e1127) * (3f - (2f * _e1127)));
                                        break;
                                    }
                                    phi_1221_ = select(0f, 1f, (_e1120 >= _e1094));
                                    break;
                                }
                            }
                            let _e1135 = phi_1221_;
                            phi_1262_ = _e1135;
                        } else {
                            if (_e790 == 2u) {
                                let _e1141 = length(((_e136 - _e786.xy) * _e786.zw));
                                switch i32(0u) {
                                    default: {
                                        let _e1143 = (_e1112 - _e1094);
                                        if (abs(_e1143) > 0.00001f) {
                                            let _e1148 = clamp(((_e1141 - _e1094) / _e1143), 0f, 1f);
                                            phi_1247_ = ((_e1148 * _e1148) * (3f - (2f * _e1148)));
                                            break;
                                        }
                                        phi_1247_ = select(0f, 1f, (_e1141 >= _e1094));
                                        break;
                                    }
                                }
                                let _e1156 = phi_1247_;
                                phi_1261_ = _e1156;
                            } else {
                                let _e1166 = textureSampleLevel(g_mask_tex, g_mask_smp, mix(_e786.xy, _e786.zw, clamp(((_e136 - _e774.xy) / max(_e774.zw, vec2<f32>(0.0001f, 0.0001f))), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f))), 0f);
                                phi_1261_ = (1f - _e1166.w);
                            }
                            let _e1170 = phi_1261_;
                            phi_1262_ = _e1170;
                        }
                        let _e1172 = phi_1262_;
                        phi_1266_ = _e1172;
                        if _e792 {
                            phi_1266_ = (1f - _e1172);
                        }
                        let _e1175 = phi_1266_;
                        phi_845_ = (_e765 * clamp(mix(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e782.z & 65535u)).x), ((((_e782.z & 32768u) << u32(16u)) | 2139095040u) | ((_e782.z & 1023u) << u32(13u))), ((_e782.z & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e1061 & 65535u)).x), ((((_e1061 & 32768u) << u32(16u)) | 2139095040u) | ((_e1061 & 1023u) << u32(13u))), ((_e1061 & 32767u) > 31744u))), _e1175), 0f, 1f));
                        phi_848_ = _e767;
                    }
                    let _e1180 = phi_845_;
                    let _e1182 = phi_848_;
                    local_26 = _e1180;
                    local_27 = _e1182;
                    local_28 = _e782.x;
                    continue;
                } else {
                    break;
                }
                continuing {
                    let _e2639 = local_26;
                    phi_844_ = _e2639;
                    let _e2642 = local_27;
                    phi_847_ = _e2642;
                    let _e2645 = local_28;
                    phi_849_ = _e2645;
                }
            }
            let _e1185 = local_7;
            let _e1187 = local_8;
            let _e1188 = (_e1185 * _e1187);
            if (_e1188 <= 0f) {
                phi_2795_ = vec4<f32>(0f, 0f, 0f, 0f);
                break;
            }
            let _e1191 = in_u002e_var_u002e_TEXCOORD9_1[0i];
            let _e1195 = in_u002e_var_u002e_TEXCOORD9_1[1i];
            let _e1198 = ((_e1191 * _e154.x) + (_e1195 * _e154.y));
            let _e1202 = ((-(_e1195) * _e154.x) + (_e1191 * _e154.y));
            let _e1203 = vec2<f32>(_e1198, _e1202);
            if (_e146 == 1u) {
                let _e1206 = in_u002e_var_u002e_TEXCOORD7_1[3i];
                let _e1207 = (_e1206 <= 0.001f);
                let _e1213 = (1f / max((max((max(_e1206, 1f) * 0.5f), 0.5f) * 1.4142135f), 0.5f));
                let _e1215 = ((_e148 & 32u) != 0u);
                if ((_e148 & 1u) != 0u) {
                    let _e1220 = in_u002e_var_u002e_TEXCOORD7_1[2i];
                    let _e1221 = select(_e1213, -1f, _e1207);
                    switch i32(0u) {
                        default: {
                            switch i32(0u) {
                                default: {
                                    if (_e1198 > 0f) {
                                        phi_1322_ = _e139.zy;
                                    } else {
                                        phi_1322_ = _e139.wx;
                                    }
                                    let _e1228 = phi_1322_;
                                    if (_e1202 > 0f) {
                                        phi_1329_ = _e1228.x;
                                    } else {
                                        phi_1329_ = _e1228.y;
                                    }
                                    let _e1233 = phi_1329_;
                                    let _e1236 = min(_e151.x, _e151.y);
                                    let _e1237 = clamp(_e1233, 0f, _e1236);
                                    let _e1241 = ((abs(_e1203) - _e151) + vec2(_e1237));
                                    local_9 = _e1236;
                                    local_10 = _e1236;
                                    local_11 = _e1236;
                                    local_12 = _e1236;
                                    if (min(_e1241.x, _e1241.y) <= 0f) {
                                        phi_1394_ = vec4<f32>(1f, 0f, 0f, 0f);
                                        phi_1395_ = (max(_e1241.x, _e1241.y) - _e1237);
                                        break;
                                    }
                                    if (_e1237 == 0f) {
                                        phi_1394_ = vec4<f32>(1f, 0f, 0f, 0f);
                                        phi_1395_ = length(_e1241);
                                        break;
                                    }
                                    let _e1250 = max(_e1237, 1f);
                                    if _e1215 {
                                        let _e1254 = sqrt(length((_e1241 * _e1241)));
                                        if (_e1254 < 0.001f) {
                                            phi_1394_ = vec4<f32>(1f, 0f, 0f, 0f);
                                            phi_1395_ = (_e1254 - _e1237);
                                            break;
                                        }
                                        let _e1258 = (_e1241 / vec2(_e1254));
                                        let _e1260 = ((_e1258 * _e1258) * _e1258);
                                        let _e1262 = inverseSqrt(dot(_e1260, _e1260));
                                        let _e1273 = (_e1260 * _e1262);
                                        phi_1394_ = vec4<f32>(_e1273.x, _e1273.y, (((((3f / _e1250) * (((_e1258.x * _e1258.x) * _e1258.y) * _e1258.y)) * _e1262) * _e1262) * _e1262), 0f);
                                        phi_1395_ = ((_e1254 - _e1237) * _e1262);
                                        break;
                                    }
                                    let _e1279 = length(_e1241);
                                    phi_1392_ = vec4<f32>(1f, 0f, 0f, 0f);
                                    if (_e1279 > 0.00001f) {
                                        let _e1282 = (_e1241 / vec2(_e1279));
                                        phi_1392_ = vec4<f32>(_e1282.x, _e1282.y, (1f / _e1250), 0f);
                                    }
                                    let _e1287 = phi_1392_;
                                    phi_1394_ = _e1287;
                                    phi_1395_ = (_e1279 - _e1237);
                                    break;
                                }
                            }
                            let _e1290 = phi_1394_;
                            let _e1292 = phi_1395_;
                            switch i32(0u) {
                                default: {
                                    phi_1404_ = true;
                                    if (_e1290.z != 0f) {
                                        phi_1404_ = (abs(_e1292) >= 0.75f);
                                    }
                                    let _e1299 = phi_1404_;
                                    if _e1299 {
                                        phi_1458_ = clamp((0.5f - _e1292), 0f, 1f);
                                        break;
                                    }
                                    let _e1304 = max(_e1290.x, _e1290.y);
                                    let _e1305 = min(_e1290.x, _e1290.y);
                                    let _e1307 = (0.5f * (_e1304 + _e1305));
                                    let _e1309 = max((_e1304 * _e1305), 0.00000001f);
                                    let _e1311 = abs(_e1292);
                                    let _e1315 = min((1f / _e1304), (max((_e1307 - _e1311), 0f) / _e1309));
                                    let _e1320 = (((0.5f - (_e1305 * _e1311)) / _e1304) - (0.5f * _e1315));
                                    let _e1330 = (_e1292 + (((0.5f * _e1290.z) * (((_e1315 * _e1315) * 0.083333336f) + (_e1320 * _e1320))) * clamp((_e1315 * 64f), 0f, 1f)));
                                    let _e1333 = max((_e1307 - abs(_e1330)), 0f);
                                    if (_e1333 < _e1305) {
                                        phi_1451_ = ((_e1333 * _e1333) / (2f * _e1309));
                                    } else {
                                        phi_1451_ = ((_e1333 - (0.5f * _e1305)) / _e1304);
                                    }
                                    let _e1342 = phi_1451_;
                                    if (_e1330 < 0f) {
                                        phi_1457_ = (1f - _e1342);
                                    } else {
                                        phi_1457_ = _e1342;
                                    }
                                    let _e1346 = phi_1457_;
                                    phi_1458_ = _e1346;
                                    break;
                                }
                            }
                            let _e1348 = phi_1458_;
                            let _e1350 = (_e151 - vec2(_e1220));
                            phi_1467_ = true;
                            if (_e1350.x > 0f) {
                                phi_1467_ = (_e1350.y <= 0f);
                            }
                            let _e1356 = phi_1467_;
                            if _e1356 {
                                phi_1686_ = _e1348;
                                break;
                            }
                            let _e1358 = local_9;
                            let _e1360 = local_10;
                            let _e1362 = local_11;
                            let _e1364 = local_12;
                            let _e1366 = min(_e139, vec4<f32>(_e1358, _e1360, _e1362, _e1364));
                            if (_e1366.x > 0f) {
                                phi_1479_ = max((_e1366.x - _e1220), 0f);
                            } else {
                                phi_1479_ = 0f;
                            }
                            let _e1372 = phi_1479_;
                            if (_e1366.y > 0f) {
                                phi_1487_ = max((_e1366.y - _e1220), 0f);
                            } else {
                                phi_1487_ = 0f;
                            }
                            let _e1378 = phi_1487_;
                            if (_e1366.z > 0f) {
                                phi_1495_ = max((_e1366.z - _e1220), 0f);
                            } else {
                                phi_1495_ = 0f;
                            }
                            let _e1384 = phi_1495_;
                            if (_e1366.w > 0f) {
                                phi_1503_ = max((_e1366.w - _e1220), 0f);
                            } else {
                                phi_1503_ = 0f;
                            }
                            let _e1390 = phi_1503_;
                            let _e1391 = vec4<f32>(_e1372, _e1378, _e1384, _e1390);
                            let _e1392 = (_e1203 - _e143.xy);
                            switch i32(0u) {
                                default: {
                                    if (_e1392.x > 0f) {
                                        phi_1515_ = _e1391.zy;
                                    } else {
                                        phi_1515_ = _e1391.wx;
                                    }
                                    let _e1399 = phi_1515_;
                                    if (_e1392.y > 0f) {
                                        phi_1523_ = _e1399.x;
                                    } else {
                                        phi_1523_ = _e1399.y;
                                    }
                                    let _e1405 = phi_1523_;
                                    let _e1408 = clamp(_e1405, 0f, min(_e1350.x, _e1350.y));
                                    let _e1412 = ((abs(_e1392) - _e1350) + vec2(_e1408));
                                    if (min(_e1412.x, _e1412.y) <= 0f) {
                                        phi_1587_ = vec4<f32>(1f, 0f, 0f, 0f);
                                        phi_1588_ = (max(_e1412.x, _e1412.y) - _e1408);
                                        break;
                                    }
                                    if (_e1408 == 0f) {
                                        phi_1587_ = vec4<f32>(1f, 0f, 0f, 0f);
                                        phi_1588_ = length(_e1412);
                                        break;
                                    }
                                    let _e1421 = max(_e1408, 1f);
                                    if _e1215 {
                                        let _e1425 = sqrt(length((_e1412 * _e1412)));
                                        if (_e1425 < 0.001f) {
                                            phi_1587_ = vec4<f32>(1f, 0f, 0f, 0f);
                                            phi_1588_ = (_e1425 - _e1408);
                                            break;
                                        }
                                        let _e1429 = (_e1412 / vec2(_e1425));
                                        let _e1431 = ((_e1429 * _e1429) * _e1429);
                                        let _e1433 = inverseSqrt(dot(_e1431, _e1431));
                                        let _e1444 = (_e1431 * _e1433);
                                        phi_1587_ = vec4<f32>(_e1444.x, _e1444.y, (((((3f / _e1421) * (((_e1429.x * _e1429.x) * _e1429.y) * _e1429.y)) * _e1433) * _e1433) * _e1433), 0f);
                                        phi_1588_ = ((_e1425 - _e1408) * _e1433);
                                        break;
                                    }
                                    let _e1450 = length(_e1412);
                                    phi_1585_ = vec4<f32>(1f, 0f, 0f, 0f);
                                    if (_e1450 > 0.00001f) {
                                        let _e1453 = (_e1412 / vec2(_e1450));
                                        phi_1585_ = vec4<f32>(_e1453.x, _e1453.y, (1f / _e1421), 0f);
                                    }
                                    let _e1458 = phi_1585_;
                                    phi_1587_ = _e1458;
                                    phi_1588_ = (_e1450 - _e1408);
                                    break;
                                }
                            }
                            let _e1461 = phi_1587_;
                            let _e1463 = phi_1588_;
                            if (_e1221 < 0f) {
                                switch i32(0u) {
                                    default: {
                                        phi_1600_ = true;
                                        if (_e1461.z != 0f) {
                                            phi_1600_ = (abs(_e1463) >= 0.75f);
                                        }
                                        let _e1471 = phi_1600_;
                                        if _e1471 {
                                            phi_1654_ = clamp((0.5f - _e1463), 0f, 1f);
                                            break;
                                        }
                                        let _e1476 = max(_e1461.x, _e1461.y);
                                        let _e1477 = min(_e1461.x, _e1461.y);
                                        let _e1479 = (0.5f * (_e1476 + _e1477));
                                        let _e1481 = max((_e1476 * _e1477), 0.00000001f);
                                        let _e1483 = abs(_e1463);
                                        let _e1487 = min((1f / _e1476), (max((_e1479 - _e1483), 0f) / _e1481));
                                        let _e1492 = (((0.5f - (_e1477 * _e1483)) / _e1476) - (0.5f * _e1487));
                                        let _e1502 = (_e1463 + (((0.5f * _e1461.z) * (((_e1487 * _e1487) * 0.083333336f) + (_e1492 * _e1492))) * clamp((_e1487 * 64f), 0f, 1f)));
                                        let _e1505 = max((_e1479 - abs(_e1502)), 0f);
                                        if (_e1505 < _e1477) {
                                            phi_1647_ = ((_e1505 * _e1505) / (2f * _e1481));
                                        } else {
                                            phi_1647_ = ((_e1505 - (0.5f * _e1477)) / _e1476);
                                        }
                                        let _e1514 = phi_1647_;
                                        if (_e1502 < 0f) {
                                            phi_1653_ = (1f - _e1514);
                                        } else {
                                            phi_1653_ = _e1514;
                                        }
                                        let _e1518 = phi_1653_;
                                        phi_1654_ = _e1518;
                                        break;
                                    }
                                }
                                let _e1520 = phi_1654_;
                                phi_1686_ = max((_e1348 - _e1520), 0f);
                                break;
                            }
                            let _e1523 = (_e1463 * _e1221);
                            let _e1524 = abs(_e1523);
                            let _e1526 = (1f + (0.3275911f * _e1524));
                            let _e1527 = (1f / _e1526);
                            let _e1540 = ((((((((((1.0614054f / _e1526) - 1.4531521f) * _e1527) + 1.4214138f) * _e1527) - 0.28449672f) * _e1527) + 0.2548296f) * _e1527) * exp((-(_e1524) * _e1524)));
                            if (_e1523 < 0f) {
                                phi_1681_ = (_e1540 - 1f);
                            } else {
                                phi_1681_ = (1f - _e1540);
                            }
                            let _e1545 = phi_1681_;
                            phi_1686_ = (_e1348 * clamp((0.5f * (1f + _e1545)), 0f, 1f));
                            break;
                        }
                    }
                    let _e1551 = phi_1686_;
                    let _e1557 = in_u002e_var_u002e_TEXCOORD4_1[3i];
                    phi_2106_ = (vec4<f32>(_e140.x, _e140.y, _e140.z, 1f) * (_e1557 * _e1551));
                } else {
                    switch i32(0u) {
                        default: {
                            if (_e1198 > 0f) {
                                phi_1703_ = _e139.zy;
                            } else {
                                phi_1703_ = _e139.wx;
                            }
                            let _e1565 = phi_1703_;
                            if (_e1202 > 0f) {
                                phi_1710_ = _e1565.x;
                            } else {
                                phi_1710_ = _e1565.y;
                            }
                            let _e1570 = phi_1710_;
                            let _e1574 = clamp(_e1570, 0f, min(_e151.x, _e151.y));
                            let _e1578 = ((abs(_e1203) - _e151) + vec2(_e1574));
                            local_13 = _e151.x;
                            local_14 = _e151.y;
                            if (min(_e1578.x, _e1578.y) <= 0f) {
                                phi_1775_ = vec4<f32>(1f, 0f, 0f, 0f);
                                phi_1776_ = (max(_e1578.x, _e1578.y) - _e1574);
                                break;
                            }
                            if (_e1574 == 0f) {
                                phi_1775_ = vec4<f32>(1f, 0f, 0f, 0f);
                                phi_1776_ = length(_e1578);
                                break;
                            }
                            let _e1587 = max(_e1574, 1f);
                            if _e1215 {
                                let _e1591 = sqrt(length((_e1578 * _e1578)));
                                if (_e1591 < 0.001f) {
                                    phi_1775_ = vec4<f32>(1f, 0f, 0f, 0f);
                                    phi_1776_ = (_e1591 - _e1574);
                                    break;
                                }
                                let _e1595 = (_e1578 / vec2(_e1591));
                                let _e1597 = ((_e1595 * _e1595) * _e1595);
                                let _e1599 = inverseSqrt(dot(_e1597, _e1597));
                                let _e1610 = (_e1597 * _e1599);
                                phi_1775_ = vec4<f32>(_e1610.x, _e1610.y, (((((3f / _e1587) * (((_e1595.x * _e1595.x) * _e1595.y) * _e1595.y)) * _e1599) * _e1599) * _e1599), 0f);
                                phi_1776_ = ((_e1591 - _e1574) * _e1599);
                                break;
                            }
                            let _e1616 = length(_e1578);
                            phi_1773_ = vec4<f32>(1f, 0f, 0f, 0f);
                            if (_e1616 > 0.00001f) {
                                let _e1619 = (_e1578 / vec2(_e1616));
                                phi_1773_ = vec4<f32>(_e1619.x, _e1619.y, (1f / _e1587), 0f);
                            }
                            let _e1624 = phi_1773_;
                            phi_1775_ = _e1624;
                            phi_1776_ = (_e1616 - _e1574);
                            break;
                        }
                    }
                    let _e1627 = phi_1775_;
                    let _e1629 = phi_1776_;
                    if _e1207 {
                        switch i32(0u) {
                            default: {
                                phi_1788_ = true;
                                if (_e1627.z != 0f) {
                                    phi_1788_ = (abs(_e1629) >= 0.75f);
                                }
                                let _e1636 = phi_1788_;
                                if _e1636 {
                                    phi_1842_ = clamp((0.5f - _e1629), 0f, 1f);
                                    break;
                                }
                                let _e1641 = max(_e1627.x, _e1627.y);
                                let _e1642 = min(_e1627.x, _e1627.y);
                                let _e1644 = (0.5f * (_e1641 + _e1642));
                                let _e1646 = max((_e1641 * _e1642), 0.00000001f);
                                let _e1648 = abs(_e1629);
                                let _e1652 = min((1f / _e1641), (max((_e1644 - _e1648), 0f) / _e1646));
                                let _e1657 = (((0.5f - (_e1642 * _e1648)) / _e1641) - (0.5f * _e1652));
                                let _e1667 = (_e1629 + (((0.5f * _e1627.z) * (((_e1652 * _e1652) * 0.083333336f) + (_e1657 * _e1657))) * clamp((_e1652 * 64f), 0f, 1f)));
                                let _e1670 = max((_e1644 - abs(_e1667)), 0f);
                                if (_e1670 < _e1642) {
                                    phi_1835_ = ((_e1670 * _e1670) / (2f * _e1646));
                                } else {
                                    phi_1835_ = ((_e1670 - (0.5f * _e1642)) / _e1641);
                                }
                                let _e1679 = phi_1835_;
                                if (_e1667 < 0f) {
                                    phi_1841_ = (1f - _e1679);
                                } else {
                                    phi_1841_ = _e1679;
                                }
                                let _e1683 = phi_1841_;
                                phi_1842_ = _e1683;
                                break;
                            }
                        }
                        let _e1685 = phi_1842_;
                        phi_1923_ = _e1685;
                    } else {
                        let _e1686 = (_e1629 * _e1213);
                        let _e1687 = abs(_e1686);
                        let _e1689 = (1f + (0.3275911f * _e1687));
                        let _e1690 = (1f / _e1689);
                        let _e1703 = ((((((((((1.0614054f / _e1689) - 1.4531521f) * _e1690) + 1.4214138f) * _e1690) - 0.28449672f) * _e1690) + 0.2548296f) * _e1690) * exp((-(_e1687) * _e1687)));
                        if (_e1686 < 0f) {
                            phi_1867_ = (_e1703 - 1f);
                        } else {
                            phi_1867_ = (1f - _e1703);
                        }
                        let _e1708 = phi_1867_;
                        let _e1712 = local_13;
                        let _e1713 = (_e1712 * _e1213);
                        let _e1714 = abs(_e1713);
                        let _e1716 = (1f + (0.3275911f * _e1714));
                        let _e1717 = (1f / _e1716);
                        let _e1730 = ((((((((((1.0614054f / _e1716) - 1.4531521f) * _e1717) + 1.4214138f) * _e1717) - 0.28449672f) * _e1717) + 0.2548296f) * _e1717) * exp((-(_e1714) * _e1714)));
                        if (_e1713 < 0f) {
                            phi_1894_ = (_e1730 - 1f);
                        } else {
                            phi_1894_ = (1f - _e1730);
                        }
                        let _e1735 = phi_1894_;
                        let _e1737 = local_14;
                        let _e1738 = (_e1737 * _e1213);
                        let _e1739 = abs(_e1738);
                        let _e1741 = (1f + (0.3275911f * _e1739));
                        let _e1742 = (1f / _e1741);
                        let _e1755 = ((((((((((1.0614054f / _e1741) - 1.4531521f) * _e1742) + 1.4214138f) * _e1742) - 0.28449672f) * _e1742) + 0.2548296f) * _e1742) * exp((-(_e1739) * _e1739)));
                        if (_e1738 < 0f) {
                            phi_1919_ = (_e1755 - 1f);
                        } else {
                            phi_1919_ = (1f - _e1755);
                        }
                        let _e1760 = phi_1919_;
                        phi_1923_ = clamp(((0.5f * (1f - _e1708)) * (_e1735 * _e1760)), 0f, 1f);
                    }
                    let _e1765 = phi_1923_;
                    let _e1767 = in_u002e_var_u002e_TEXCOORD7_1[2i];
                    let _e1770 = max((_e151 - vec2(_e1767)), vec2<f32>(0f, 0f));
                    let _e1773 = max((_e139 - vec4(_e1767)), vec4<f32>(0f, 0f, 0f, 0f));
                    phi_1938_ = false;
                    if (_e1770.x > 0f) {
                        phi_1938_ = (_e1770.y > 0f);
                    }
                    let _e1779 = phi_1938_;
                    phi_2097_ = _e1765;
                    if _e1779 {
                        let _e1781 = (_e1203 + _e143.xy);
                        switch i32(0u) {
                            default: {
                                if (_e1781.x > 0f) {
                                    phi_1952_ = _e1773.zy;
                                } else {
                                    phi_1952_ = _e1773.wx;
                                }
                                let _e1788 = phi_1952_;
                                if (_e1781.y > 0f) {
                                    phi_1960_ = _e1788.x;
                                } else {
                                    phi_1960_ = _e1788.y;
                                }
                                let _e1794 = phi_1960_;
                                let _e1797 = clamp(_e1794, 0f, min(_e1770.x, _e1770.y));
                                let _e1801 = ((abs(_e1781) - _e1770) + vec2(_e1797));
                                if (min(_e1801.x, _e1801.y) <= 0f) {
                                    phi_2024_ = vec4<f32>(1f, 0f, 0f, 0f);
                                    phi_2025_ = (max(_e1801.x, _e1801.y) - _e1797);
                                    break;
                                }
                                if (_e1797 == 0f) {
                                    phi_2024_ = vec4<f32>(1f, 0f, 0f, 0f);
                                    phi_2025_ = length(_e1801);
                                    break;
                                }
                                let _e1810 = max(_e1797, 1f);
                                if _e1215 {
                                    let _e1814 = sqrt(length((_e1801 * _e1801)));
                                    if (_e1814 < 0.001f) {
                                        phi_2024_ = vec4<f32>(1f, 0f, 0f, 0f);
                                        phi_2025_ = (_e1814 - _e1797);
                                        break;
                                    }
                                    let _e1818 = (_e1801 / vec2(_e1814));
                                    let _e1820 = ((_e1818 * _e1818) * _e1818);
                                    let _e1822 = inverseSqrt(dot(_e1820, _e1820));
                                    let _e1833 = (_e1820 * _e1822);
                                    phi_2024_ = vec4<f32>(_e1833.x, _e1833.y, (((((3f / _e1810) * (((_e1818.x * _e1818.x) * _e1818.y) * _e1818.y)) * _e1822) * _e1822) * _e1822), 0f);
                                    phi_2025_ = ((_e1814 - _e1797) * _e1822);
                                    break;
                                }
                                let _e1839 = length(_e1801);
                                phi_2022_ = vec4<f32>(1f, 0f, 0f, 0f);
                                if (_e1839 > 0.00001f) {
                                    let _e1842 = (_e1801 / vec2(_e1839));
                                    phi_2022_ = vec4<f32>(_e1842.x, _e1842.y, (1f / _e1810), 0f);
                                }
                                let _e1847 = phi_2022_;
                                phi_2024_ = _e1847;
                                phi_2025_ = (_e1839 - _e1797);
                                break;
                            }
                        }
                        let _e1850 = phi_2024_;
                        let _e1852 = phi_2025_;
                        switch i32(0u) {
                            default: {
                                phi_2034_ = true;
                                if (_e1850.z != 0f) {
                                    phi_2034_ = (abs(_e1852) >= 0.75f);
                                }
                                let _e1859 = phi_2034_;
                                if _e1859 {
                                    phi_2088_ = clamp((0.5f - _e1852), 0f, 1f);
                                    break;
                                }
                                let _e1864 = max(_e1850.x, _e1850.y);
                                let _e1865 = min(_e1850.x, _e1850.y);
                                let _e1867 = (0.5f * (_e1864 + _e1865));
                                let _e1869 = max((_e1864 * _e1865), 0.00000001f);
                                let _e1871 = abs(_e1852);
                                let _e1875 = min((1f / _e1864), (max((_e1867 - _e1871), 0f) / _e1869));
                                let _e1880 = (((0.5f - (_e1865 * _e1871)) / _e1864) - (0.5f * _e1875));
                                let _e1890 = (_e1852 + (((0.5f * _e1850.z) * (((_e1875 * _e1875) * 0.083333336f) + (_e1880 * _e1880))) * clamp((_e1875 * 64f), 0f, 1f)));
                                let _e1893 = max((_e1867 - abs(_e1890)), 0f);
                                if (_e1893 < _e1865) {
                                    phi_2081_ = ((_e1893 * _e1893) / (2f * _e1869));
                                } else {
                                    phi_2081_ = ((_e1893 - (0.5f * _e1865)) / _e1864);
                                }
                                let _e1902 = phi_2081_;
                                if (_e1890 < 0f) {
                                    phi_2087_ = (1f - _e1902);
                                } else {
                                    phi_2087_ = _e1902;
                                }
                                let _e1906 = phi_2087_;
                                phi_2088_ = _e1906;
                                break;
                            }
                        }
                        let _e1908 = phi_2088_;
                        if _e1207 {
                            phi_2096_ = max((_e1765 - _e1908), 0f);
                        } else {
                            phi_2096_ = (_e1765 * (1f - _e1908));
                        }
                        let _e1914 = phi_2096_;
                        phi_2097_ = _e1914;
                    }
                    let _e1916 = phi_2097_;
                    let _e1922 = in_u002e_var_u002e_TEXCOORD4_1[3i];
                    phi_2106_ = (vec4<f32>(_e140.x, _e140.y, _e140.z, 1f) * (_e1922 * _e1916));
                }
                let _e1926 = phi_2106_;
                phi_2742_ = _e1926;
            } else {
                switch i32(0u) {
                    default: {
                        if (_e1198 > 0f) {
                            phi_2117_ = _e139.zy;
                        } else {
                            phi_2117_ = _e139.wx;
                        }
                        let _e1934 = phi_2117_;
                        if (_e1202 > 0f) {
                            phi_2124_ = _e1934.x;
                        } else {
                            phi_2124_ = _e1934.y;
                        }
                        let _e1939 = phi_2124_;
                        let _e1943 = clamp(_e1939, 0f, min(_e151.x, _e151.y));
                        let _e1947 = ((abs(_e1203) - _e151) + vec2(_e1943));
                        if (min(_e1947.x, _e1947.y) <= 0f) {
                            phi_2189_ = vec4<f32>(1f, 0f, 0f, 0f);
                            phi_2190_ = (max(_e1947.x, _e1947.y) - _e1943);
                            break;
                        }
                        if (_e1943 == 0f) {
                            phi_2189_ = vec4<f32>(1f, 0f, 0f, 0f);
                            phi_2190_ = length(_e1947);
                            break;
                        }
                        let _e1956 = max(_e1943, 1f);
                        if ((_e148 & 32u) != 0u) {
                            let _e1960 = sqrt(length((_e1947 * _e1947)));
                            if (_e1960 < 0.001f) {
                                phi_2189_ = vec4<f32>(1f, 0f, 0f, 0f);
                                phi_2190_ = (_e1960 - _e1943);
                                break;
                            }
                            let _e1964 = (_e1947 / vec2(_e1960));
                            let _e1966 = ((_e1964 * _e1964) * _e1964);
                            let _e1968 = inverseSqrt(dot(_e1966, _e1966));
                            let _e1979 = (_e1966 * _e1968);
                            phi_2189_ = vec4<f32>(_e1979.x, _e1979.y, (((((3f / _e1956) * (((_e1964.x * _e1964.x) * _e1964.y) * _e1964.y)) * _e1968) * _e1968) * _e1968), 0f);
                            phi_2190_ = ((_e1960 - _e1943) * _e1968);
                            break;
                        }
                        let _e1985 = length(_e1947);
                        phi_2187_ = vec4<f32>(1f, 0f, 0f, 0f);
                        if (_e1985 > 0.00001f) {
                            let _e1988 = (_e1947 / vec2(_e1985));
                            phi_2187_ = vec4<f32>(_e1988.x, _e1988.y, (1f / _e1956), 0f);
                        }
                        let _e1993 = phi_2187_;
                        phi_2189_ = _e1993;
                        phi_2190_ = (_e1985 - _e1943);
                        break;
                    }
                }
                let _e1996 = phi_2189_;
                let _e1998 = phi_2190_;
                let _e2000 = ((_e1203 + _e151) / _e150);
                if ((_e148 & 3u) == 3u) {
                    let _e2004 = in_u002e_var_u002e_TEXCOORD10_1[0i];
                    let _e2005 = (_e2004 & 65535u);
                    let _e2012 = ((_e2004 >> u32(20u)) & 3u);
                    if (_e2012 == 1u) {
                        let _e2018 = _e143.xy;
                        let _e2019 = length(_e2018);
                        if (_e2019 > 0.0001f) {
                            phi_2221_ = (_e2018 / vec2(_e2019));
                        } else {
                            phi_2221_ = vec2<f32>(0f, 1f);
                        }
                        let _e2024 = phi_2221_;
                        phi_2267_ = clamp((0.5f + (dot((_e2000 - vec2<f32>(0.5f, 0.5f)), _e2024) / (2f * max((0.5f * (abs(_e2024.x) + abs(_e2024.y))), 0.0001f)))), 0f, 1f);
                    } else {
                        if (_e2012 == 2u) {
                            phi_2266_ = clamp(length(((_e2000 - _e143.xy) * 2f)), 0f, 1f);
                        } else {
                            phi_2265_ = 0f;
                            if (_e2012 == 3u) {
                                let _e2046 = (_e2000 - _e143.xy);
                                let _e2050 = g_grad_stops.member[_e2005].p0_;
                                if ((abs(_e2046.x) + abs(_e2046.y)) > 0.000001f) {
                                    phi_2261_ = atan2(_e2046.y, _e2046.x);
                                } else {
                                    phi_2261_ = 0f;
                                }
                                let _e2059 = phi_2261_;
                                phi_2265_ = fract(((_e2059 - _e2050) * 0.15915494f));
                            }
                            let _e2064 = phi_2265_;
                            phi_2266_ = _e2064;
                        }
                        let _e2066 = phi_2266_;
                        phi_2267_ = _e2066;
                    }
                    let _e2068 = phi_2267_;
                    let _e2072 = g_grad_stops.member[_e2005].rgba8_;
                    let _e2076 = g_grad_stops.member[_e2005].pos;
                    phi_2273_ = 1u;
                    phi_2276_ = _e2076;
                    phi_2278_ = _e2072;
                    loop {
                        let _e2078 = phi_2273_;
                        let _e2080 = phi_2276_;
                        let _e2082 = phi_2278_;
                        phi_2289_ = _e2080;
                        phi_2290_ = _e2082;
                        local_15 = _e2082;
                        local_16 = _e2082;
                        local_17 = _e2082;
                        local_18 = _e2082;
                        local_19 = _e2080;
                        local_20 = _e2080;
                        local_21 = _e2080;
                        if (_e2078 < clamp(((_e2004 >> u32(16u)) & 15u), 2u, 8u)) {
                            let _e2084 = (_e2005 + _e2078);
                            let _e2088 = g_grad_stops.member[_e2084].rgba8_;
                            let _e2092 = g_grad_stops.member[_e2084].pos;
                            local_29 = _e2092;
                            local_30 = _e2088;
                            if (_e2068 < _e2092) {
                                phi_2289_ = _e2092;
                                phi_2290_ = _e2088;
                                break;
                            }
                            continue;
                        } else {
                            break;
                        }
                        continuing {
                            phi_2273_ = (_e2078 + 1u);
                            let _e2739 = local_29;
                            phi_2276_ = _e2739;
                            let _e2742 = local_30;
                            phi_2278_ = _e2742;
                        }
                    }
                    let _e2096 = phi_2289_;
                    let _e2098 = phi_2290_;
                    let _e2100 = local_15;
                    let _e2104 = local_16;
                    let _e2110 = local_17;
                    let _e2116 = local_18;
                    let _e2122 = (vec4<f32>(f32((_e2100 & 255u)), f32(((_e2104 >> u32(8u)) & 255u)), f32(((_e2110 >> u32(16u)) & 255u)), f32(((_e2116 >> u32(24u)) & 255u))) * 0.003921569f);
                    if (_e2122.x <= 0.04045f) {
                        phi_2314_ = (_e2122.x * 0.07739938f);
                    } else {
                        phi_2314_ = pow(max(((_e2122.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e2131 = phi_2314_;
                    if (_e2122.y <= 0.04045f) {
                        phi_2325_ = (_e2122.y * 0.07739938f);
                    } else {
                        phi_2325_ = pow(max(((_e2122.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e2140 = phi_2325_;
                    if (_e2122.z <= 0.04045f) {
                        phi_2336_ = (_e2122.z * 0.07739938f);
                    } else {
                        phi_2336_ = pow(max(((_e2122.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e2149 = phi_2336_;
                    let _e2151 = vec4<f32>(_e2131, _e2140, _e2149, _e2122.w);
                    let _e2167 = (vec4<f32>(f32((_e2098 & 255u)), f32(((_e2098 >> u32(8u)) & 255u)), f32(((_e2098 >> u32(16u)) & 255u)), f32(((_e2098 >> u32(24u)) & 255u))) * 0.003921569f);
                    if (_e2167.x <= 0.04045f) {
                        phi_2362_ = (_e2167.x * 0.07739938f);
                    } else {
                        phi_2362_ = pow(max(((_e2167.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e2176 = phi_2362_;
                    if (_e2167.y <= 0.04045f) {
                        phi_2373_ = (_e2167.y * 0.07739938f);
                    } else {
                        phi_2373_ = pow(max(((_e2167.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e2185 = phi_2373_;
                    if (_e2167.z <= 0.04045f) {
                        phi_2384_ = (_e2167.z * 0.07739938f);
                    } else {
                        phi_2384_ = pow(max(((_e2167.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e2194 = phi_2384_;
                    let _e2196 = vec4<f32>(_e2176, _e2185, _e2194, _e2167.w);
                    let _e2198 = local_19;
                    let _e2199 = (_e2096 - _e2198);
                    if (_e2199 > 0.000001f) {
                        let _e2202 = local_20;
                        phi_2397_ = clamp(((_e2068 - _e2202) / _e2199), 0f, 1f);
                    } else {
                        let _e2207 = local_21;
                        phi_2397_ = select(1f, 0f, (_e2068 < _e2207));
                    }
                    let _e2211 = phi_2397_;
                    if (((_e2004 >> u32(22u)) & 1u) != 0u) {
                        let _e2212 = _e2151.xyz;
                        let _e2218 = pow(max(vec3<f32>(dot(_e2212, vec3<f32>(0.41222146f, 0.53633255f, 0.051445995f)), dot(_e2212, vec3<f32>(0.2119035f, 0.6806995f, 0.10739696f)), dot(_e2212, vec3<f32>(0.08830246f, 0.28171885f, 0.6299787f))), vec3<f32>(0f, 0f, 0f)), vec3<f32>(0.33333334f, 0.33333334f, 0.33333334f));
                        let _e2223 = _e2196.xyz;
                        let _e2229 = pow(max(vec3<f32>(dot(_e2223, vec3<f32>(0.41222146f, 0.53633255f, 0.051445995f)), dot(_e2223, vec3<f32>(0.2119035f, 0.6806995f, 0.10739696f)), dot(_e2223, vec3<f32>(0.08830246f, 0.28171885f, 0.6299787f))), vec3<f32>(0f, 0f, 0f)), vec3<f32>(0.33333334f, 0.33333334f, 0.33333334f));
                        let _e2235 = mix(vec3<f32>(dot(_e2218, vec3<f32>(0.21045426f, 0.7936178f, -0.004072047f)), dot(_e2218, vec3<f32>(1.9779985f, -2.4285922f, 0.4505937f)), dot(_e2218, vec3<f32>(0.025904037f, 0.78277177f, -0.80867577f))), vec3<f32>(dot(_e2229, vec3<f32>(0.21045426f, 0.7936178f, -0.004072047f)), dot(_e2229, vec3<f32>(1.9779985f, -2.4285922f, 0.4505937f)), dot(_e2229, vec3<f32>(0.025904037f, 0.78277177f, -0.80867577f))), vec3(_e2211));
                        let _e2251 = vec3<f32>(((_e2235.x + (0.39633778f * _e2235.y)) + (0.21580376f * _e2235.z)), ((_e2235.x - (0.105561346f * _e2235.y)) - (0.06385417f * _e2235.z)), ((_e2235.x - (0.08948418f * _e2235.y)) - (1.2914855f * _e2235.z)));
                        let _e2253 = ((_e2251 * _e2251) * _e2251);
                        let _e2258 = clamp(vec3<f32>(dot(_e2253, vec3<f32>(4.0767417f, -3.3077116f, 0.23096994f)), dot(_e2253, vec3<f32>(-1.268438f, 2.6097574f, -0.34131938f)), dot(_e2253, vec3<f32>(-0.0041960864f, -0.7034186f, 1.7076147f))), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                        phi_2455_ = vec4<f32>(_e2258.x, _e2258.y, _e2258.z, mix(_e2122.w, _e2167.w, _e2211));
                    } else {
                        phi_2455_ = mix(_e2151, _e2196, vec4(_e2211));
                    }
                    let _e2267 = phi_2455_;
                    phi_2498_ = _e2267;
                    phi_2499_ = true;
                } else {
                    if ((_e148 & 1u) != 0u) {
                        let _e2270 = _e143.xy;
                        let _e2271 = length(_e2270);
                        if (_e2271 > 0.0001f) {
                            phi_2469_ = (_e2270 / vec2(_e2271));
                        } else {
                            phi_2469_ = vec2<f32>(0f, 1f);
                        }
                        let _e2276 = phi_2469_;
                        phi_2496_ = mix(_e140, _e141, vec4(clamp((0.5f + (dot((_e2000 - vec2<f32>(0.5f, 0.5f)), _e2276) / (2f * max((0.5f * (abs(_e2276.x) + abs(_e2276.y))), 0.0001f)))), 0f, 1f)));
                        phi_2497_ = true;
                    } else {
                        let _e2293 = ((_e148 & 2u) != 0u);
                        phi_2495_ = _e140;
                        if _e2293 {
                            phi_2495_ = mix(_e140, _e141, vec4(clamp(length(((_e2000 - vec2<f32>(0.5f, 0.5f)) * 2f)), 0f, 1f)));
                        }
                        let _e2301 = phi_2495_;
                        phi_2496_ = _e2301;
                        phi_2497_ = _e2293;
                    }
                    let _e2303 = phi_2496_;
                    let _e2305 = phi_2497_;
                    phi_2498_ = _e2303;
                    phi_2499_ = _e2305;
                }
                let _e2307 = phi_2498_;
                let _e2309 = phi_2499_;
                phi_2582_ = _e2307;
                if _e2309 {
                    let _e2314 = clamp(_e2307, vec4<f32>(0f, 0f, 0f, 0f), vec4<f32>(1f, 1f, 1f, 1f));
                    if (_e2314.x <= 0.0031308f) {
                        phi_2517_ = (_e2314.x * 12.92f);
                    } else {
                        phi_2517_ = ((1.055f * pow(max(_e2314.x, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e2323 = phi_2517_;
                    if (_e2314.y <= 0.0031308f) {
                        phi_2528_ = (_e2314.y * 12.92f);
                    } else {
                        phi_2528_ = ((1.055f * pow(max(_e2314.y, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e2332 = phi_2528_;
                    if (_e2314.z <= 0.0031308f) {
                        phi_2539_ = (_e2314.z * 12.92f);
                    } else {
                        phi_2539_ = ((1.055f * pow(max(_e2314.z, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e2341 = phi_2539_;
                    let _e2348 = clamp((vec4<f32>(_e2323, _e2332, _e2341, f32()).xyz + vec3(((fract((52.982918f * fract(dot(_e136, vec2<f32>(0.06711056f, 0.00583715f))))) - 0.5f) * 0.003921569f))), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                    if (_e2348.x <= 0.04045f) {
                        phi_2557_ = (_e2348.x * 0.07739938f);
                    } else {
                        phi_2557_ = pow(max(((_e2348.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e2357 = phi_2557_;
                    if (_e2348.y <= 0.04045f) {
                        phi_2568_ = (_e2348.y * 0.07739938f);
                    } else {
                        phi_2568_ = pow(max(((_e2348.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e2366 = phi_2568_;
                    if (_e2348.z <= 0.04045f) {
                        phi_2579_ = (_e2348.z * 0.07739938f);
                    } else {
                        phi_2579_ = pow(max(((_e2348.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e2375 = phi_2579_;
                    phi_2582_ = vec4<f32>(_e2357, _e2366, _e2375, _e2307.w);
                }
                let _e2379 = phi_2582_;
                let _e2381 = in_u002e_var_u002e_TEXCOORD7_1[2i];
                let _e2383 = in_u002e_var_u002e_TEXCOORD7_1[3i];
                let _e2385 = (1f / max(_e2383, 0.5f));
                let _e2386 = (_e1998 * _e2385);
                switch i32(0u) {
                    default: {
                        let _e2389 = (_e1996.z != 0f);
                        phi_2598_ = true;
                        local_22 = _e2389;
                        local_23 = _e1996.z;
                        if _e2389 {
                            phi_2598_ = (abs(_e2386) >= 0.75f);
                        }
                        let _e2393 = phi_2598_;
                        if _e2393 {
                            phi_2652_ = clamp((0.5f - _e2386), 0f, 1f);
                            break;
                        }
                        let _e2398 = max(_e1996.x, _e1996.y);
                        let _e2399 = min(_e1996.x, _e1996.y);
                        let _e2401 = (0.5f * (_e2398 + _e2399));
                        let _e2403 = max((_e2398 * _e2399), 0.00000001f);
                        let _e2405 = abs(_e2386);
                        let _e2409 = min((1f / _e2398), (max((_e2401 - _e2405), 0f) / _e2403));
                        let _e2414 = (((0.5f - (_e2399 * _e2405)) / _e2398) - (0.5f * _e2409));
                        let _e2424 = (_e2386 + (((0.5f * _e1996.z) * (((_e2409 * _e2409) * 0.083333336f) + (_e2414 * _e2414))) * clamp((_e2409 * 64f), 0f, 1f)));
                        let _e2427 = max((_e2401 - abs(_e2424)), 0f);
                        if (_e2427 < _e2399) {
                            phi_2645_ = ((_e2427 * _e2427) / (2f * _e2403));
                        } else {
                            phi_2645_ = ((_e2427 - (0.5f * _e2399)) / _e2398);
                        }
                        let _e2436 = phi_2645_;
                        if (_e2424 < 0f) {
                            phi_2651_ = (1f - _e2436);
                        } else {
                            phi_2651_ = _e2436;
                        }
                        let _e2440 = phi_2651_;
                        phi_2652_ = _e2440;
                        break;
                    }
                }
                let _e2442 = phi_2652_;
                if (_e2381 > 0f) {
                    let _e2445 = ((_e1998 + _e2381) * _e2385);
                    switch i32(0u) {
                        default: {
                            let _e2448 = local_22;
                            phi_2665_ = true;
                            if _e2448 {
                                phi_2665_ = (abs(_e2445) >= 0.75f);
                            }
                            let _e2452 = phi_2665_;
                            if _e2452 {
                                phi_2719_ = clamp((0.5f - _e2445), 0f, 1f);
                                break;
                            }
                            let _e2457 = max(_e1996.x, _e1996.y);
                            let _e2458 = min(_e1996.x, _e1996.y);
                            let _e2460 = (0.5f * (_e2457 + _e2458));
                            let _e2462 = max((_e2457 * _e2458), 0.00000001f);
                            let _e2464 = abs(_e2445);
                            let _e2468 = min((1f / _e2457), (max((_e2460 - _e2464), 0f) / _e2462));
                            let _e2473 = (((0.5f - (_e2458 * _e2464)) / _e2457) - (0.5f * _e2468));
                            let _e2475 = local_23;
                            let _e2485 = (_e2445 + (((0.5f * _e2475) * (((_e2468 * _e2468) * 0.083333336f) + (_e2473 * _e2473))) * clamp((_e2468 * 64f), 0f, 1f)));
                            let _e2488 = max((_e2460 - abs(_e2485)), 0f);
                            if (_e2488 < _e2458) {
                                phi_2712_ = ((_e2488 * _e2488) / (2f * _e2462));
                            } else {
                                phi_2712_ = ((_e2488 - (0.5f * _e2458)) / _e2457);
                            }
                            let _e2497 = phi_2712_;
                            if (_e2485 < 0f) {
                                phi_2718_ = (1f - _e2497);
                            } else {
                                phi_2718_ = _e2497;
                            }
                            let _e2501 = phi_2718_;
                            phi_2719_ = _e2501;
                            break;
                        }
                    }
                    let _e2503 = phi_2719_;
                    phi_2720_ = _e2503;
                } else {
                    phi_2720_ = _e2442;
                }
                let _e2505 = phi_2720_;
                let _e2507 = max((_e2442 - _e2505), 0f);
                let _e2513 = in_u002e_var_u002e_TEXCOORD6_1[3i];
                phi_2742_ = ((vec4<f32>(_e142.x, _e142.y, _e142.z, 1f) * (_e2513 * _e2507)) + ((vec4<f32>(_e2379.x, _e2379.y, _e2379.z, 1f) * _e2379.w) * (_e2505 + (_e2507 * (1f - _e2513)))));
            }
            let _e2528 = phi_2742_;
            let _e2529 = (_e2528 * _e1188);
            phi_2750_ = false;
            if ((_e148 & 2147483648u) != 0u) {
                phi_2750_ = (_e2529.w > 0.00001f);
            }
            let _e2535 = phi_2750_;
            phi_2794_ = _e2529;
            if _e2535 {
                let _e2540 = clamp((_e2529.xyz / vec3(_e2529.w)), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                if (_e2540.x <= 0.0031308f) {
                    phi_2768_ = (_e2540.x * 12.92f);
                } else {
                    phi_2768_ = ((1.055f * pow(max(_e2540.x, 0f), 0.41666666f)) - 0.055f);
                }
                let _e2549 = phi_2768_;
                if (_e2540.y <= 0.0031308f) {
                    phi_2779_ = (_e2540.y * 12.92f);
                } else {
                    phi_2779_ = ((1.055f * pow(max(_e2540.y, 0f), 0.41666666f)) - 0.055f);
                }
                let _e2558 = phi_2779_;
                if (_e2540.z <= 0.0031308f) {
                    phi_2790_ = (_e2540.z * 12.92f);
                } else {
                    phi_2790_ = ((1.055f * pow(max(_e2540.z, 0f), 0.41666666f)) - 0.055f);
                }
                let _e2567 = phi_2790_;
                let _e2569 = (vec3<f32>(_e2549, _e2558, _e2567) * _e2529.w);
                phi_2794_ = vec4<f32>(_e2569.x, _e2569.y, _e2569.z, _e2529.w);
            }
            let _e2576 = phi_2794_;
            phi_2795_ = _e2576;
            break;
        }
    }
    let _e2578 = phi_2795_;
    out_u002e_var_u002e_SV_Target0_ = _e2578;
    return;
}

@fragment
fn ps_main(@location(0) in_u002e_var_u002e_TEXCOORD0_: vec2<f32>, @location(1) @interpolate(flat) in_u002e_var_u002e_TEXCOORD1_: vec4<f32>, @location(2) @interpolate(flat) in_u002e_var_u002e_TEXCOORD2_: vec4<f32>, @location(3) @interpolate(flat) in_u002e_var_u002e_TEXCOORD3_: vec4<f32>, @location(4) @interpolate(flat) in_u002e_var_u002e_TEXCOORD4_: vec4<f32>, @location(5) @interpolate(flat) in_u002e_var_u002e_TEXCOORD5_: vec4<f32>, @location(6) @interpolate(flat) in_u002e_var_u002e_TEXCOORD6_: vec4<f32>, @location(7) @interpolate(flat) in_u002e_var_u002e_TEXCOORD7_: vec4<f32>, @location(8) @interpolate(flat) in_u002e_var_u002e_TEXCOORD8_: vec4<u32>, @location(9) @interpolate(flat) in_u002e_var_u002e_TEXCOORD9_: vec2<f32>, @location(10) @interpolate(flat) in_u002e_var_u002e_TEXCOORD10_: vec4<u32>) -> @location(0) vec4<f32> {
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
    in_u002e_var_u002e_TEXCOORD10_1 = in_u002e_var_u002e_TEXCOORD10_;
    ps_main_1();
    let _e23 = out_u002e_var_u002e_SV_Target0_;
    return _e23;
}
