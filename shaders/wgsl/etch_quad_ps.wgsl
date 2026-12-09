// HLSL source SHA-256 c65ed70dc87e0707415137d11f387a371abd2dfc4dd3dcf1b2256b970a97e0b2
struct ClipShapeGpu {
    bounds: vec4<f32>,
    radii: vec4<f32>,
    meta_: vec4<u32>,
    mask_params: vec4<f32>,
}

struct typeStructuredBufferClipShapeGpu {
    member: array<ClipShapeGpu>,
}

struct GradientStop {
    rgba8_: u32,
    pos: f32,
    p0_: f32,
    p1_: f32,
}

struct typeStructuredBufferGradientStop {
    member: array<GradientStop>,
}

@group(2) @binding(0)
var g_mask_tex: texture_2d<f32>;
@group(2) @binding(1)
var g_mask_smp: sampler;
@group(2) @binding(2)
var<storage> g_clip_shapes: typeStructuredBufferClipShapeGpu;
@group(2) @binding(3)
var<storage> g_grad_stops: typeStructuredBufferGradientStop;
var<private> invarTEXCOORD0_1: vec2<f32>;
var<private> invarTEXCOORD1_1: vec4<f32>;
var<private> invarTEXCOORD2_1: vec4<f32>;
var<private> invarTEXCOORD3_1: vec4<f32>;
var<private> invarTEXCOORD4_1: vec4<f32>;
var<private> invarTEXCOORD5_1: vec4<f32>;
var<private> invarTEXCOORD6_1: vec4<f32>;
var<private> invarTEXCOORD7_1: vec4<f32>;
var<private> invarTEXCOORD8_1: vec4<u32>;
var<private> invarTEXCOORD9_1: vec2<f32>;
var<private> invarTEXCOORD10_1: vec4<u32>;
var<private> outvarSV_Target0_: vec4<f32>;

fn ps_main_1() {
    var phi_226_: vec2<f32>;
    var phi_266_: f32;
    var phi_270_: f32;
    var phi_271_: f32;
    var phi_272_: f32;
    var phi_278_: u32;
    var phi_281_: f32;
    var phi_283_: u32;
    var phi_294_: f32;
    var phi_295_: u32;
    var local: u32;
    var local_1: u32;
    var local_2: u32;
    var local_3: u32;
    var phi_319_: f32;
    var phi_330_: f32;
    var phi_341_: f32;
    var phi_367_: f32;
    var phi_378_: f32;
    var phi_389_: f32;
    var local_4: f32;
    var local_5: f32;
    var local_6: f32;
    var phi_402_: f32;
    var phi_460_: vec4<f32>;
    var phi_474_: vec2<f32>;
    var phi_500_: vec4<f32>;
    var phi_501_: vec4<f32>;
    var phi_502_: bool;
    var phi_503_: vec4<f32>;
    var phi_504_: bool;
    var phi_522_: f32;
    var phi_533_: f32;
    var phi_544_: f32;
    var phi_562_: f32;
    var phi_573_: f32;
    var phi_584_: f32;
    var phi_586_: vec4<f32>;
    var phi_617_: vec4<f32>;
    var phi_634_: f32;
    var phi_645_: f32;
    var phi_656_: f32;
    var phi_659_: vec4<f32>;
    var phi_680_: bool;
    var phi_696_: vec2<f32>;
    var phi_704_: f32;
    var phi_717_: bool;
    var phi_733_: f32;
    var phi_750_: f32;
    var phi_756_: f32;
    var phi_760_: f32;
    var phi_763_: f32;
    var phi_765_: u32;
    var phi_803_: vec2<f32>;
    var phi_811_: f32;
    var phi_824_: bool;
    var phi_840_: f32;
    var phi_857_: f32;
    var phi_863_: f32;
    var phi_888_: f32;
    var phi_902_: f32;
    var phi_926_: f32;
    var phi_940_: f32;
    var phi_964_: f32;
    var phi_978_: f32;
    var phi_1002_: f32;
    var phi_1016_: f32;
    var phi_1026_: f32;
    var phi_1038_: f32;
    var phi_1048_: f32;
    var phi_1060_: f32;
    var phi_1084_: f32;
    var phi_1098_: f32;
    var phi_1122_: f32;
    var phi_1136_: f32;
    var phi_1160_: f32;
    var phi_1174_: f32;
    var phi_1198_: f32;
    var phi_1212_: f32;
    var phi_1240_: f32;
    var phi_1266_: f32;
    var phi_1280_: f32;
    var phi_1281_: f32;
    var phi_1285_: f32;
    var phi_761_: f32;
    var phi_764_: f32;
    var local_7: f32;
    var local_8: f32;
    var phi_1341_: vec2<f32>;
    var phi_1348_: f32;
    var phi_1361_: bool;
    var phi_1377_: f32;
    var phi_1394_: f32;
    var phi_1405_: bool;
    var local_9: f32;
    var local_10: f32;
    var local_11: f32;
    var local_12: f32;
    var phi_1417_: f32;
    var phi_1425_: f32;
    var phi_1433_: f32;
    var phi_1441_: f32;
    var phi_1453_: vec2<f32>;
    var phi_1461_: f32;
    var phi_1473_: bool;
    var phi_1489_: f32;
    var phi_1506_: f32;
    var phi_1538_: f32;
    var phi_1543_: f32;
    var phi_1560_: vec2<f32>;
    var phi_1567_: f32;
    var phi_1580_: bool;
    var phi_1596_: f32;
    var phi_1613_: f32;
    var phi_1643_: f32;
    var local_13: f32;
    var phi_1670_: f32;
    var local_14: f32;
    var phi_1695_: f32;
    var phi_1699_: f32;
    var phi_1714_: bool;
    var phi_1728_: vec2<f32>;
    var phi_1736_: f32;
    var phi_1748_: bool;
    var phi_1764_: f32;
    var phi_1781_: f32;
    var phi_1791_: f32;
    var phi_1792_: f32;
    var phi_1801_: vec4<f32>;
    var phi_1812_: vec2<f32>;
    var phi_1819_: f32;
    var phi_1832_: bool;
    var phi_1848_: f32;
    var phi_1865_: f32;
    var phi_1896_: vec2<f32>;
    var phi_1936_: f32;
    var phi_1940_: f32;
    var phi_1941_: f32;
    var phi_1942_: f32;
    var phi_1948_: u32;
    var phi_1951_: f32;
    var phi_1953_: u32;
    var phi_1964_: f32;
    var phi_1965_: u32;
    var local_15: u32;
    var local_16: u32;
    var local_17: u32;
    var local_18: u32;
    var phi_1989_: f32;
    var phi_2000_: f32;
    var phi_2011_: f32;
    var phi_2037_: f32;
    var phi_2048_: f32;
    var phi_2059_: f32;
    var local_19: f32;
    var local_20: f32;
    var local_21: f32;
    var phi_2072_: f32;
    var phi_2130_: vec4<f32>;
    var phi_2144_: vec2<f32>;
    var phi_2170_: vec4<f32>;
    var phi_2171_: vec4<f32>;
    var phi_2172_: bool;
    var phi_2173_: vec4<f32>;
    var phi_2174_: bool;
    var phi_2192_: f32;
    var phi_2203_: f32;
    var phi_2214_: f32;
    var phi_2232_: f32;
    var phi_2243_: f32;
    var phi_2254_: f32;
    var phi_2257_: vec4<f32>;
    var phi_2275_: f32;
    var phi_2297_: vec4<f32>;
    var phi_2305_: bool;
    var phi_2323_: f32;
    var phi_2334_: f32;
    var phi_2345_: f32;
    var phi_2349_: vec4<f32>;
    var phi_2350_: vec4<f32>;
    var local_22: f32;
    var local_23: u32;
    var local_24: f32;
    var local_25: f32;
    var local_26: u32;
    var local_27: f32;
    var local_28: u32;

    let _e135 = invarTEXCOORD0_1;
    let _e136 = invarTEXCOORD1_1;
    let _e137 = invarTEXCOORD2_1;
    let _e138 = invarTEXCOORD3_1;
    let _e139 = invarTEXCOORD4_1;
    let _e140 = invarTEXCOORD5_1;
    let _e141 = invarTEXCOORD6_1;
    let _e142 = invarTEXCOORD7_1;
    switch bitcast<i32>(0u) {
        default: {
            let _e145 = invarTEXCOORD8_1[0i];
            let _e147 = invarTEXCOORD8_1[1i];
            let _e149 = max(_e136.zw, vec2<f32>(0.0001f, 0.0001f));
            let _e150 = (_e149 * 0.5f);
            let _e153 = (_e135 - (_e136.xy + _e150));
            if ((_e147 & 536870912u) != 0u) {
                let _e157 = ((_e153 + _e150) / _e149);
                if ((_e147 & 3u) == 3u) {
                    let _e161 = invarTEXCOORD10_1[0i];
                    let _e162 = (_e161 & 65535u);
                    let _e169 = ((_e161 >> bitcast<u32>(20u)) & 3u);
                    if (_e169 == 1u) {
                        let _e175 = _e142.xy;
                        let _e176 = length(_e175);
                        if (_e176 > 0.0001f) {
                            phi_226_ = (_e175 / vec2(_e176));
                        } else {
                            phi_226_ = vec2<f32>(0f, 1f);
                        }
                        let _e181 = phi_226_;
                        phi_272_ = clamp((0.5f + (dot((_e157 - vec2<f32>(0.5f, 0.5f)), _e181) / (2f * max((0.5f * (abs(_e181.x) + abs(_e181.y))), 0.0001f)))), 0f, 1f);
                    } else {
                        if (_e169 == 2u) {
                            phi_271_ = clamp(length(((_e157 - _e142.xy) * 2f)), 0f, 1f);
                        } else {
                            phi_270_ = 0f;
                            if (_e169 == 3u) {
                                let _e203 = (_e157 - _e142.xy);
                                let _e207 = g_grad_stops.member[_e162].p0_;
                                if ((abs(_e203.x) + abs(_e203.y)) > 0.000001f) {
                                    phi_266_ = atan2(_e203.y, _e203.x);
                                } else {
                                    phi_266_ = 0f;
                                }
                                let _e216 = phi_266_;
                                phi_270_ = fract(((_e216 - _e207) * 0.15915494f));
                            }
                            let _e221 = phi_270_;
                            phi_271_ = _e221;
                        }
                        let _e223 = phi_271_;
                        phi_272_ = _e223;
                    }
                    let _e225 = phi_272_;
                    let _e229 = g_grad_stops.member[_e162].rgba8_;
                    let _e233 = g_grad_stops.member[_e162].pos;
                    phi_278_ = 1u;
                    phi_281_ = _e233;
                    phi_283_ = _e229;
                    loop {
                        let _e235 = phi_278_;
                        let _e237 = phi_281_;
                        let _e239 = phi_283_;
                        phi_294_ = _e237;
                        phi_295_ = _e239;
                        local = _e239;
                        local_1 = _e239;
                        local_2 = _e239;
                        local_3 = _e239;
                        local_4 = _e237;
                        local_5 = _e237;
                        local_6 = _e237;
                        if (_e235 < clamp(((_e161 >> bitcast<u32>(16u)) & 15u), 2u, 8u)) {
                            let _e241 = (_e162 + _e235);
                            let _e245 = g_grad_stops.member[_e241].rgba8_;
                            let _e249 = g_grad_stops.member[_e241].pos;
                            local_22 = _e249;
                            local_23 = _e245;
                            if (_e225 < _e249) {
                                phi_294_ = _e249;
                                phi_295_ = _e245;
                                break;
                            }
                            continue;
                        } else {
                            break;
                        }
                        continuing {
                            phi_278_ = (_e235 + 1u);
                            let _e2175 = local_22;
                            phi_281_ = _e2175;
                            let _e2178 = local_23;
                            phi_283_ = _e2178;
                        }
                    }
                    let _e253 = phi_294_;
                    let _e255 = phi_295_;
                    let _e257 = local;
                    let _e261 = local_1;
                    let _e267 = local_2;
                    let _e273 = local_3;
                    let _e279 = (vec4<f32>(f32((_e257 & 255u)), f32(((_e261 >> bitcast<u32>(8u)) & 255u)), f32(((_e267 >> bitcast<u32>(16u)) & 255u)), f32(((_e273 >> bitcast<u32>(24u)) & 255u))) * 0.003921569f);
                    if (_e279.x <= 0.04045f) {
                        phi_319_ = (_e279.x * 0.07739938f);
                    } else {
                        phi_319_ = pow(max(((_e279.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e288 = phi_319_;
                    if (_e279.y <= 0.04045f) {
                        phi_330_ = (_e279.y * 0.07739938f);
                    } else {
                        phi_330_ = pow(max(((_e279.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e297 = phi_330_;
                    if (_e279.z <= 0.04045f) {
                        phi_341_ = (_e279.z * 0.07739938f);
                    } else {
                        phi_341_ = pow(max(((_e279.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e306 = phi_341_;
                    let _e308 = vec4<f32>(_e288, _e297, _e306, _e279.w);
                    let _e324 = (vec4<f32>(f32((_e255 & 255u)), f32(((_e255 >> bitcast<u32>(8u)) & 255u)), f32(((_e255 >> bitcast<u32>(16u)) & 255u)), f32(((_e255 >> bitcast<u32>(24u)) & 255u))) * 0.003921569f);
                    if (_e324.x <= 0.04045f) {
                        phi_367_ = (_e324.x * 0.07739938f);
                    } else {
                        phi_367_ = pow(max(((_e324.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e333 = phi_367_;
                    if (_e324.y <= 0.04045f) {
                        phi_378_ = (_e324.y * 0.07739938f);
                    } else {
                        phi_378_ = pow(max(((_e324.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e342 = phi_378_;
                    if (_e324.z <= 0.04045f) {
                        phi_389_ = (_e324.z * 0.07739938f);
                    } else {
                        phi_389_ = pow(max(((_e324.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e351 = phi_389_;
                    let _e353 = vec4<f32>(_e333, _e342, _e351, _e324.w);
                    let _e355 = local_4;
                    let _e356 = (_e253 - _e355);
                    if (_e356 > 0.000001f) {
                        let _e359 = local_5;
                        phi_402_ = clamp(((_e225 - _e359) / _e356), 0f, 1f);
                    } else {
                        let _e364 = local_6;
                        phi_402_ = select(1f, 0f, (_e225 < _e364));
                    }
                    let _e368 = phi_402_;
                    if (((_e161 >> bitcast<u32>(22u)) & 1u) != 0u) {
                        let _e369 = _e308.xyz;
                        let _e375 = pow(max(vec3<f32>(dot(_e369, vec3<f32>(0.41222146f, 0.53633255f, 0.051445995f)), dot(_e369, vec3<f32>(0.2119035f, 0.6806995f, 0.10739696f)), dot(_e369, vec3<f32>(0.08830246f, 0.28171885f, 0.6299787f))), vec3<f32>(0f, 0f, 0f)), vec3<f32>(0.33333334f, 0.33333334f, 0.33333334f));
                        let _e380 = _e353.xyz;
                        let _e386 = pow(max(vec3<f32>(dot(_e380, vec3<f32>(0.41222146f, 0.53633255f, 0.051445995f)), dot(_e380, vec3<f32>(0.2119035f, 0.6806995f, 0.10739696f)), dot(_e380, vec3<f32>(0.08830246f, 0.28171885f, 0.6299787f))), vec3<f32>(0f, 0f, 0f)), vec3<f32>(0.33333334f, 0.33333334f, 0.33333334f));
                        let _e392 = mix(vec3<f32>(dot(_e375, vec3<f32>(0.21045426f, 0.7936178f, -0.004072047f)), dot(_e375, vec3<f32>(1.9779985f, -2.4285922f, 0.4505937f)), dot(_e375, vec3<f32>(0.025904037f, 0.78277177f, -0.80867577f))), vec3<f32>(dot(_e386, vec3<f32>(0.21045426f, 0.7936178f, -0.004072047f)), dot(_e386, vec3<f32>(1.9779985f, -2.4285922f, 0.4505937f)), dot(_e386, vec3<f32>(0.025904037f, 0.78277177f, -0.80867577f))), vec3(_e368));
                        let _e408 = vec3<f32>(((_e392.x + (0.39633778f * _e392.y)) + (0.21580376f * _e392.z)), ((_e392.x - (0.105561346f * _e392.y)) - (0.06385417f * _e392.z)), ((_e392.x - (0.08948418f * _e392.y)) - (1.2914855f * _e392.z)));
                        let _e410 = ((_e408 * _e408) * _e408);
                        let _e415 = clamp(vec3<f32>(dot(_e410, vec3<f32>(4.0767417f, -3.3077116f, 0.23096994f)), dot(_e410, vec3<f32>(-1.268438f, 2.6097574f, -0.34131938f)), dot(_e410, vec3<f32>(-0.0041960864f, -0.7034186f, 1.7076147f))), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                        phi_460_ = vec4<f32>(_e415.x, _e415.y, _e415.z, mix(_e279.w, _e324.w, _e368));
                    } else {
                        phi_460_ = mix(_e308, _e353, vec4(_e368));
                    }
                    let _e424 = phi_460_;
                    phi_503_ = _e424;
                    phi_504_ = true;
                } else {
                    if ((_e147 & 1u) != 0u) {
                        let _e427 = _e142.xy;
                        let _e428 = length(_e427);
                        if (_e428 > 0.0001f) {
                            phi_474_ = (_e427 / vec2(_e428));
                        } else {
                            phi_474_ = vec2<f32>(0f, 1f);
                        }
                        let _e433 = phi_474_;
                        phi_501_ = mix(_e139, _e140, vec4(clamp((0.5f + (dot((_e157 - vec2<f32>(0.5f, 0.5f)), _e433) / (2f * max((0.5f * (abs(_e433.x) + abs(_e433.y))), 0.0001f)))), 0f, 1f)));
                        phi_502_ = true;
                    } else {
                        let _e450 = ((_e147 & 2u) != 0u);
                        phi_500_ = _e139;
                        if _e450 {
                            phi_500_ = mix(_e139, _e140, vec4(clamp(length(((_e157 - vec2<f32>(0.5f, 0.5f)) * 2f)), 0f, 1f)));
                        }
                        let _e458 = phi_500_;
                        phi_501_ = _e458;
                        phi_502_ = _e450;
                    }
                    let _e460 = phi_501_;
                    let _e462 = phi_502_;
                    phi_503_ = _e460;
                    phi_504_ = _e462;
                }
                let _e464 = phi_503_;
                let _e466 = phi_504_;
                phi_586_ = _e464;
                if _e466 {
                    let _e471 = clamp(_e464, vec4<f32>(0f, 0f, 0f, 0f), vec4<f32>(1f, 1f, 1f, 1f));
                    if (_e471.x <= 0.0031308f) {
                        phi_522_ = (_e471.x * 12.92f);
                    } else {
                        phi_522_ = ((1.055f * pow(max(_e471.x, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e480 = phi_522_;
                    if (_e471.y <= 0.0031308f) {
                        phi_533_ = (_e471.y * 12.92f);
                    } else {
                        phi_533_ = ((1.055f * pow(max(_e471.y, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e489 = phi_533_;
                    if (_e471.z <= 0.0031308f) {
                        phi_544_ = (_e471.z * 12.92f);
                    } else {
                        phi_544_ = ((1.055f * pow(max(_e471.z, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e498 = phi_544_;
                    let _e505 = clamp((vec4<f32>(_e480, _e489, _e498, f32()).xyz + vec3(((fract((52.982918f * fract(dot(_e135, vec2<f32>(0.06711056f, 0.00583715f))))) - 0.5f) * 0.003921569f))), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                    if (_e505.x <= 0.04045f) {
                        phi_562_ = (_e505.x * 0.07739938f);
                    } else {
                        phi_562_ = pow(max(((_e505.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e514 = phi_562_;
                    if (_e505.y <= 0.04045f) {
                        phi_573_ = (_e505.y * 0.07739938f);
                    } else {
                        phi_573_ = pow(max(((_e505.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e523 = phi_573_;
                    if (_e505.z <= 0.04045f) {
                        phi_584_ = (_e505.z * 0.07739938f);
                    } else {
                        phi_584_ = pow(max(((_e505.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e532 = phi_584_;
                    phi_586_ = vec4<f32>(_e514, _e523, _e532, f32());
                }
                let _e535 = phi_586_;
                let _e537 = invarTEXCOORD7_1[2i];
                let _e541 = vec4<f32>(_e535.x, _e535.y, _e535.z, 1f);
                phi_617_ = _e541;
                if (_e537 > 0f) {
                    let _e544 = (abs(_e153) - _e150);
                    let _e557 = invarTEXCOORD6_1[3i];
                    let _e559 = (vec4<f32>(_e141.x, _e141.y, _e141.z, 1f) * (_e557 * (1f - clamp((0.5f - (max(_e544.x, _e544.y) + _e537)), 0f, 1f))));
                    phi_617_ = (_e559 + (_e541 * (1f - _e559.w)));
                }
                let _e565 = phi_617_;
                phi_659_ = _e565;
                if ((_e147 & 2147483648u) != 0u) {
                    let _e569 = clamp(_e565.xyz, vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                    if (_e569.x <= 0.0031308f) {
                        phi_634_ = (_e569.x * 12.92f);
                    } else {
                        phi_634_ = ((1.055f * pow(max(_e569.x, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e578 = phi_634_;
                    if (_e569.y <= 0.0031308f) {
                        phi_645_ = (_e569.y * 12.92f);
                    } else {
                        phi_645_ = ((1.055f * pow(max(_e569.y, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e587 = phi_645_;
                    if (_e569.z <= 0.0031308f) {
                        phi_656_ = (_e569.z * 12.92f);
                    } else {
                        phi_656_ = ((1.055f * pow(max(_e569.z, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e596 = phi_656_;
                    let _e597 = vec3<f32>(_e578, _e587, _e596);
                    phi_659_ = vec4<f32>(_e597.x, _e597.y, _e597.z, _e565.w);
                }
                let _e604 = phi_659_;
                phi_2350_ = _e604;
                break;
            }
            let _e606 = invarTEXCOORD8_1[3i];
            let _e607 = bitcast<f32>(_e606);
            let _e611 = invarTEXCOORD8_1[2i];
            let _e612 = _e137.zw;
            let _e613 = _e137.xy;
            let _e616 = (max((_e612 - _e613), vec2<f32>(0f, 0f)) * 0.5f);
            let _e619 = (_e135 - ((_e613 + _e612) * 0.5f));
            phi_680_ = false;
            if ((_e147 & 4u) != 0u) {
                phi_680_ = (_e607 != 0f);
            }
            let _e622 = phi_680_;
            if _e622 {
                let _e624 = vec4(abs(_e607));
                switch bitcast<i32>(0u) {
                    default: {
                        if (_e619.x > 0f) {
                            phi_696_ = _e624.zy;
                        } else {
                            phi_696_ = _e624.wx;
                        }
                        let _e632 = phi_696_;
                        if (_e619.y > 0f) {
                            phi_704_ = _e632.x;
                        } else {
                            phi_704_ = _e632.y;
                        }
                        let _e638 = phi_704_;
                        let _e643 = max(min(_e638, min(_e616.x, _e616.y)), 0f);
                        let _e647 = ((abs(_e619) - _e616) + vec2(_e643));
                        phi_717_ = false;
                        if (_e607 < 0f) {
                            phi_717_ = (_e643 > 0f);
                        }
                        let _e650 = phi_717_;
                        if _e650 {
                            let _e651 = max(_e647, vec2<f32>(0f, 0f));
                            let _e652 = (_e651 * _e651);
                            let _e654 = sqrt(length(_e652));
                            if (_e654 > 0.0001f) {
                                phi_733_ = (length((_e652 * _e651)) / ((_e654 * _e654) * _e654));
                            } else {
                                phi_733_ = 1f;
                            }
                            let _e662 = phi_733_;
                            phi_750_ = (((min(max(_e647.x, _e647.y), 0f) + _e654) - _e643) / max(_e662, 0.0001f));
                            break;
                        }
                        phi_750_ = ((min(max(_e647.x, _e647.y), 0f) + length(max(_e647, vec2<f32>(0f, 0f)))) - _e643);
                        break;
                    }
                }
                let _e680 = phi_750_;
                phi_756_ = _e680;
            } else {
                let _e682 = (abs(_e619) - _e616);
                phi_756_ = max(_e682.x, _e682.y);
            }
            let _e687 = phi_756_;
            phi_760_ = 1f;
            phi_763_ = clamp((0.5f - _e687), 0f, 1f);
            phi_765_ = _e611;
            loop {
                let _e691 = phi_760_;
                let _e693 = phi_763_;
                let _e695 = phi_765_;
                local_7 = _e693;
                local_8 = _e691;
                if (_e695 != 0u) {
                    let _e700 = g_clip_shapes.member[_e695].bounds;
                    let _e704 = g_clip_shapes.member[_e695].radii;
                    let _e708 = g_clip_shapes.member[_e695].meta_;
                    let _e712 = g_clip_shapes.member[_e695].mask_params;
                    let _e716 = ((_e708.y >> bitcast<u32>(1u)) & 7u);
                    let _e718 = ((_e708.y & 16u) != 0u);
                    if (_e716 == 0u) {
                        let _e721 = (_e700.zw * 0.5f);
                        let _e724 = ((_e135 - _e700.xy) - _e721);
                        switch bitcast<i32>(0u) {
                            default: {
                                if (_e724.x > 0f) {
                                    phi_803_ = _e704.zy;
                                } else {
                                    phi_803_ = _e704.wx;
                                }
                                let _e733 = phi_803_;
                                if (_e724.y > 0f) {
                                    phi_811_ = _e733.x;
                                } else {
                                    phi_811_ = _e733.y;
                                }
                                let _e739 = phi_811_;
                                let _e744 = max(min(_e739, min(_e721.x, _e721.y)), 0f);
                                let _e748 = ((abs(_e724) - _e721) + vec2(_e744));
                                phi_824_ = false;
                                if ((_e708.y & 1u) != 0u) {
                                    phi_824_ = (_e744 > 0f);
                                }
                                let _e751 = phi_824_;
                                if _e751 {
                                    let _e752 = max(_e748, vec2<f32>(0f, 0f));
                                    let _e753 = (_e752 * _e752);
                                    let _e755 = sqrt(length(_e753));
                                    if (_e755 > 0.0001f) {
                                        phi_840_ = (length((_e753 * _e752)) / ((_e755 * _e755) * _e755));
                                    } else {
                                        phi_840_ = 1f;
                                    }
                                    let _e763 = phi_840_;
                                    phi_857_ = (((min(max(_e748.x, _e748.y), 0f) + _e755) - _e744) / max(_e763, 0.0001f));
                                    break;
                                }
                                phi_857_ = ((min(max(_e748.x, _e748.y), 0f) + length(max(_e748, vec2<f32>(0f, 0f)))) - _e744);
                                break;
                            }
                        }
                        let _e781 = phi_857_;
                        let _e783 = clamp((0.5f - _e781), 0f, 1f);
                        phi_863_ = _e783;
                        if _e718 {
                            phi_863_ = (1f - _e783);
                        }
                        let _e786 = phi_863_;
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e793 = ((_e708.z & 32768u) << bitcast<u32>(16u));
                                let _e796 = (((_e708.z & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e797 = (_e708.z & 1023u);
                                if (_e796 == 0u) {
                                    if (_e797 == 0u) {
                                        phi_902_ = bitcast<f32>(_e793);
                                        break;
                                    }
                                    let _e801 = f32(_e797);
                                    if (_e793 != 0u) {
                                        phi_888_ = (_e801 * -0.000000059604645f);
                                    } else {
                                        phi_888_ = (_e801 * 0.000000059604645f);
                                    }
                                    let _e806 = phi_888_;
                                    phi_902_ = _e806;
                                    break;
                                }
                                if (_e796 == 31u) {
                                    phi_902_ = bitcast<f32>(((_e793 | 2139095040u) | (_e797 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_902_ = bitcast<f32>(((_e793 | ((_e796 + 112u) << bitcast<u32>(23u))) | (_e797 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e822 = phi_902_;
                        let _e824 = (_e708.z >> bitcast<u32>(16u));
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e829 = ((_e824 & 32768u) << bitcast<u32>(16u));
                                let _e832 = (((_e824 & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e833 = (_e824 & 1023u);
                                if (_e832 == 0u) {
                                    if (_e833 == 0u) {
                                        phi_940_ = bitcast<f32>(_e829);
                                        break;
                                    }
                                    let _e837 = f32(_e833);
                                    if (_e829 != 0u) {
                                        phi_926_ = (_e837 * -0.000000059604645f);
                                    } else {
                                        phi_926_ = (_e837 * 0.000000059604645f);
                                    }
                                    let _e842 = phi_926_;
                                    phi_940_ = _e842;
                                    break;
                                }
                                if (_e832 == 31u) {
                                    phi_940_ = bitcast<f32>(((_e829 | 2139095040u) | (_e833 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_940_ = bitcast<f32>(((_e829 | ((_e832 + 112u) << bitcast<u32>(23u))) | (_e833 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e858 = phi_940_;
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e864 = ((_e708.w & 32768u) << bitcast<u32>(16u));
                                let _e867 = (((_e708.w & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e868 = (_e708.w & 1023u);
                                if (_e867 == 0u) {
                                    if (_e868 == 0u) {
                                        phi_978_ = bitcast<f32>(_e864);
                                        break;
                                    }
                                    let _e872 = f32(_e868);
                                    if (_e864 != 0u) {
                                        phi_964_ = (_e872 * -0.000000059604645f);
                                    } else {
                                        phi_964_ = (_e872 * 0.000000059604645f);
                                    }
                                    let _e877 = phi_964_;
                                    phi_978_ = _e877;
                                    break;
                                }
                                if (_e867 == 31u) {
                                    phi_978_ = bitcast<f32>(((_e864 | 2139095040u) | (_e868 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_978_ = bitcast<f32>(((_e864 | ((_e867 + 112u) << bitcast<u32>(23u))) | (_e868 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e893 = phi_978_;
                        let _e895 = (_e708.w >> bitcast<u32>(16u));
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e900 = ((_e895 & 32768u) << bitcast<u32>(16u));
                                let _e903 = (((_e895 & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e904 = (_e895 & 1023u);
                                if (_e903 == 0u) {
                                    if (_e904 == 0u) {
                                        phi_1016_ = bitcast<f32>(_e900);
                                        break;
                                    }
                                    let _e908 = f32(_e904);
                                    if (_e900 != 0u) {
                                        phi_1002_ = (_e908 * -0.000000059604645f);
                                    } else {
                                        phi_1002_ = (_e908 * 0.000000059604645f);
                                    }
                                    let _e913 = phi_1002_;
                                    phi_1016_ = _e913;
                                    break;
                                }
                                if (_e903 == 31u) {
                                    phi_1016_ = bitcast<f32>(((_e900 | 2139095040u) | (_e904 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_1016_ = bitcast<f32>(((_e900 | ((_e903 + 112u) << bitcast<u32>(23u))) | (_e904 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e929 = phi_1016_;
                        phi_1026_ = _e691;
                        if (_e822 > 0f) {
                            let _e932 = invarTEXCOORD0_1[1i];
                            phi_1026_ = (_e691 * smoothstep(0f, _e822, (_e932 - _e700.y)));
                        }
                        let _e938 = phi_1026_;
                        phi_1038_ = _e938;
                        if (_e858 > 0f) {
                            let _e944 = invarTEXCOORD0_1[1i];
                            phi_1038_ = (_e938 * smoothstep(0f, _e858, ((_e700.y + _e700.w) - _e944)));
                        }
                        let _e949 = phi_1038_;
                        phi_1048_ = _e949;
                        if (_e893 > 0f) {
                            let _e952 = invarTEXCOORD0_1[0i];
                            phi_1048_ = (_e949 * smoothstep(0f, _e893, (_e952 - _e700.x)));
                        }
                        let _e958 = phi_1048_;
                        phi_1060_ = _e958;
                        if (_e929 > 0f) {
                            let _e964 = invarTEXCOORD0_1[0i];
                            phi_1060_ = (_e958 * smoothstep(0f, _e929, ((_e700.x + _e700.z) - _e964)));
                        }
                        let _e969 = phi_1060_;
                        phi_761_ = _e969;
                        phi_764_ = min(_e693, _e786);
                    } else {
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e975 = ((_e708.z & 32768u) << bitcast<u32>(16u));
                                let _e978 = (((_e708.z & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e979 = (_e708.z & 1023u);
                                if (_e978 == 0u) {
                                    if (_e979 == 0u) {
                                        phi_1098_ = bitcast<f32>(_e975);
                                        break;
                                    }
                                    let _e983 = f32(_e979);
                                    if (_e975 != 0u) {
                                        phi_1084_ = (_e983 * -0.000000059604645f);
                                    } else {
                                        phi_1084_ = (_e983 * 0.000000059604645f);
                                    }
                                    let _e988 = phi_1084_;
                                    phi_1098_ = _e988;
                                    break;
                                }
                                if (_e978 == 31u) {
                                    phi_1098_ = bitcast<f32>(((_e975 | 2139095040u) | (_e979 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_1098_ = bitcast<f32>(((_e975 | ((_e978 + 112u) << bitcast<u32>(23u))) | (_e979 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e1004 = phi_1098_;
                        let _e1006 = (_e708.z >> bitcast<u32>(16u));
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e1011 = ((_e1006 & 32768u) << bitcast<u32>(16u));
                                let _e1014 = (((_e1006 & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e1015 = (_e1006 & 1023u);
                                if (_e1014 == 0u) {
                                    if (_e1015 == 0u) {
                                        phi_1136_ = bitcast<f32>(_e1011);
                                        break;
                                    }
                                    let _e1019 = f32(_e1015);
                                    if (_e1011 != 0u) {
                                        phi_1122_ = (_e1019 * -0.000000059604645f);
                                    } else {
                                        phi_1122_ = (_e1019 * 0.000000059604645f);
                                    }
                                    let _e1024 = phi_1122_;
                                    phi_1136_ = _e1024;
                                    break;
                                }
                                if (_e1014 == 31u) {
                                    phi_1136_ = bitcast<f32>(((_e1011 | 2139095040u) | (_e1015 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_1136_ = bitcast<f32>(((_e1011 | ((_e1014 + 112u) << bitcast<u32>(23u))) | (_e1015 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e1040 = phi_1136_;
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e1046 = ((_e708.w & 32768u) << bitcast<u32>(16u));
                                let _e1049 = (((_e708.w & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e1050 = (_e708.w & 1023u);
                                if (_e1049 == 0u) {
                                    if (_e1050 == 0u) {
                                        phi_1174_ = bitcast<f32>(_e1046);
                                        break;
                                    }
                                    let _e1054 = f32(_e1050);
                                    if (_e1046 != 0u) {
                                        phi_1160_ = (_e1054 * -0.000000059604645f);
                                    } else {
                                        phi_1160_ = (_e1054 * 0.000000059604645f);
                                    }
                                    let _e1059 = phi_1160_;
                                    phi_1174_ = _e1059;
                                    break;
                                }
                                if (_e1049 == 31u) {
                                    phi_1174_ = bitcast<f32>(((_e1046 | 2139095040u) | (_e1050 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_1174_ = bitcast<f32>(((_e1046 | ((_e1049 + 112u) << bitcast<u32>(23u))) | (_e1050 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e1075 = phi_1174_;
                        let _e1077 = (_e708.w >> bitcast<u32>(16u));
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e1082 = ((_e1077 & 32768u) << bitcast<u32>(16u));
                                let _e1085 = (((_e1077 & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e1086 = (_e1077 & 1023u);
                                if (_e1085 == 0u) {
                                    if (_e1086 == 0u) {
                                        phi_1212_ = bitcast<f32>(_e1082);
                                        break;
                                    }
                                    let _e1090 = f32(_e1086);
                                    if (_e1082 != 0u) {
                                        phi_1198_ = (_e1090 * -0.000000059604645f);
                                    } else {
                                        phi_1198_ = (_e1090 * 0.000000059604645f);
                                    }
                                    let _e1095 = phi_1198_;
                                    phi_1212_ = _e1095;
                                    break;
                                }
                                if (_e1085 == 31u) {
                                    phi_1212_ = bitcast<f32>(((_e1082 | 2139095040u) | (_e1086 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_1212_ = bitcast<f32>(((_e1082 | ((_e1085 + 112u) << bitcast<u32>(23u))) | (_e1086 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e1111 = phi_1212_;
                        if (_e716 == 1u) {
                            let _e1119 = clamp(((dot(_e135, _e712.xy) - _e712.z) * _e712.w), 0f, 1f);
                            switch bitcast<i32>(0u) {
                                default: {
                                    let _e1121 = (_e1111 - _e1075);
                                    if (abs(_e1121) > 0.00001f) {
                                        let _e1126 = clamp(((_e1119 - _e1075) / _e1121), 0f, 1f);
                                        phi_1240_ = ((_e1126 * _e1126) * (3f - (2f * _e1126)));
                                        break;
                                    }
                                    phi_1240_ = select(0f, 1f, (_e1119 >= _e1075));
                                    break;
                                }
                            }
                            let _e1134 = phi_1240_;
                            phi_1281_ = _e1134;
                        } else {
                            if (_e716 == 2u) {
                                let _e1140 = length(((_e135 - _e712.xy) * _e712.zw));
                                switch bitcast<i32>(0u) {
                                    default: {
                                        let _e1142 = (_e1111 - _e1075);
                                        if (abs(_e1142) > 0.00001f) {
                                            let _e1147 = clamp(((_e1140 - _e1075) / _e1142), 0f, 1f);
                                            phi_1266_ = ((_e1147 * _e1147) * (3f - (2f * _e1147)));
                                            break;
                                        }
                                        phi_1266_ = select(0f, 1f, (_e1140 >= _e1075));
                                        break;
                                    }
                                }
                                let _e1155 = phi_1266_;
                                phi_1280_ = _e1155;
                            } else {
                                let _e1165 = textureSampleLevel(g_mask_tex, g_mask_smp, mix(_e712.xy, _e712.zw, clamp(((_e135 - _e700.xy) / max(_e700.zw, vec2<f32>(0.0001f, 0.0001f))), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f))), 0f);
                                phi_1280_ = (1f - _e1165.w);
                            }
                            let _e1169 = phi_1280_;
                            phi_1281_ = _e1169;
                        }
                        let _e1171 = phi_1281_;
                        phi_1285_ = _e1171;
                        if _e718 {
                            phi_1285_ = (1f - _e1171);
                        }
                        let _e1174 = phi_1285_;
                        phi_761_ = (_e691 * clamp(mix(_e1004, _e1040, _e1174), 0f, 1f));
                        phi_764_ = _e693;
                    }
                    let _e1179 = phi_761_;
                    let _e1181 = phi_764_;
                    local_24 = _e1179;
                    local_25 = _e1181;
                    local_26 = _e708.x;
                    continue;
                } else {
                    break;
                }
                continuing {
                    let _e2223 = local_24;
                    phi_760_ = _e2223;
                    let _e2226 = local_25;
                    phi_763_ = _e2226;
                    let _e2229 = local_26;
                    phi_765_ = _e2229;
                }
            }
            let _e1184 = local_7;
            let _e1186 = local_8;
            let _e1187 = (_e1184 * _e1186);
            if (_e1187 <= 0f) {
                phi_2350_ = vec4<f32>(0f, 0f, 0f, 0f);
                break;
            }
            let _e1190 = invarTEXCOORD9_1[0i];
            let _e1194 = invarTEXCOORD9_1[1i];
            let _e1197 = ((_e1190 * _e153.x) + (_e1194 * _e153.y));
            let _e1201 = ((-(_e1194) * _e153.x) + (_e1190 * _e153.y));
            let _e1202 = vec2<f32>(_e1197, _e1201);
            if (_e145 == 1u) {
                let _e1205 = invarTEXCOORD7_1[3i];
                let _e1206 = (_e1205 <= 0.001f);
                let _e1212 = (1f / max((max((max(_e1205, 1f) * 0.5f), 0.5f) * 1.4142135f), 0.5f));
                let _e1214 = ((_e147 & 32u) != 0u);
                if ((_e147 & 1u) != 0u) {
                    let _e1219 = invarTEXCOORD7_1[2i];
                    let _e1220 = select(_e1212, -1f, _e1206);
                    switch bitcast<i32>(0u) {
                        default: {
                            switch bitcast<i32>(0u) {
                                default: {
                                    if (_e1197 > 0f) {
                                        phi_1341_ = _e138.zy;
                                    } else {
                                        phi_1341_ = _e138.wx;
                                    }
                                    let _e1227 = phi_1341_;
                                    if (_e1201 > 0f) {
                                        phi_1348_ = _e1227.x;
                                    } else {
                                        phi_1348_ = _e1227.y;
                                    }
                                    let _e1232 = phi_1348_;
                                    let _e1235 = min(_e150.x, _e150.y);
                                    let _e1237 = max(min(_e1232, _e1235), 0f);
                                    let _e1241 = ((abs(_e1202) - _e150) + vec2(_e1237));
                                    phi_1361_ = false;
                                    local_9 = _e1235;
                                    local_10 = _e1235;
                                    local_11 = _e1235;
                                    local_12 = _e1235;
                                    if _e1214 {
                                        phi_1361_ = (_e1237 > 0f);
                                    }
                                    let _e1244 = phi_1361_;
                                    if _e1244 {
                                        let _e1245 = max(_e1241, vec2<f32>(0f, 0f));
                                        let _e1246 = (_e1245 * _e1245);
                                        let _e1248 = sqrt(length(_e1246));
                                        if (_e1248 > 0.0001f) {
                                            phi_1377_ = (length((_e1246 * _e1245)) / ((_e1248 * _e1248) * _e1248));
                                        } else {
                                            phi_1377_ = 1f;
                                        }
                                        let _e1256 = phi_1377_;
                                        phi_1394_ = (((min(max(_e1241.x, _e1241.y), 0f) + _e1248) - _e1237) / max(_e1256, 0.0001f));
                                        break;
                                    }
                                    phi_1394_ = ((min(max(_e1241.x, _e1241.y), 0f) + length(max(_e1241, vec2<f32>(0f, 0f)))) - _e1237);
                                    break;
                                }
                            }
                            let _e1274 = phi_1394_;
                            let _e1276 = clamp((0.5f - _e1274), 0f, 1f);
                            let _e1278 = (_e150 - vec2(_e1219));
                            phi_1405_ = true;
                            if (_e1278.x > 0f) {
                                phi_1405_ = (_e1278.y <= 0f);
                            }
                            let _e1284 = phi_1405_;
                            if _e1284 {
                                phi_1543_ = _e1276;
                                break;
                            }
                            let _e1286 = local_9;
                            let _e1288 = local_10;
                            let _e1290 = local_11;
                            let _e1292 = local_12;
                            let _e1294 = min(_e138, vec4<f32>(_e1286, _e1288, _e1290, _e1292));
                            if (_e1294.x > 0f) {
                                phi_1417_ = max((_e1294.x - _e1219), 0f);
                            } else {
                                phi_1417_ = 0f;
                            }
                            let _e1300 = phi_1417_;
                            if (_e1294.y > 0f) {
                                phi_1425_ = max((_e1294.y - _e1219), 0f);
                            } else {
                                phi_1425_ = 0f;
                            }
                            let _e1306 = phi_1425_;
                            if (_e1294.z > 0f) {
                                phi_1433_ = max((_e1294.z - _e1219), 0f);
                            } else {
                                phi_1433_ = 0f;
                            }
                            let _e1312 = phi_1433_;
                            if (_e1294.w > 0f) {
                                phi_1441_ = max((_e1294.w - _e1219), 0f);
                            } else {
                                phi_1441_ = 0f;
                            }
                            let _e1318 = phi_1441_;
                            let _e1319 = vec4<f32>(_e1300, _e1306, _e1312, _e1318);
                            let _e1320 = (_e1202 - _e142.xy);
                            switch bitcast<i32>(0u) {
                                default: {
                                    if (_e1320.x > 0f) {
                                        phi_1453_ = _e1319.zy;
                                    } else {
                                        phi_1453_ = _e1319.wx;
                                    }
                                    let _e1327 = phi_1453_;
                                    if (_e1320.y > 0f) {
                                        phi_1461_ = _e1327.x;
                                    } else {
                                        phi_1461_ = _e1327.y;
                                    }
                                    let _e1333 = phi_1461_;
                                    let _e1337 = max(min(_e1333, min(_e1278.x, _e1278.y)), 0f);
                                    let _e1341 = ((abs(_e1320) - _e1278) + vec2(_e1337));
                                    phi_1473_ = false;
                                    if _e1214 {
                                        phi_1473_ = (_e1337 > 0f);
                                    }
                                    let _e1344 = phi_1473_;
                                    if _e1344 {
                                        let _e1345 = max(_e1341, vec2<f32>(0f, 0f));
                                        let _e1346 = (_e1345 * _e1345);
                                        let _e1348 = sqrt(length(_e1346));
                                        if (_e1348 > 0.0001f) {
                                            phi_1489_ = (length((_e1346 * _e1345)) / ((_e1348 * _e1348) * _e1348));
                                        } else {
                                            phi_1489_ = 1f;
                                        }
                                        let _e1356 = phi_1489_;
                                        phi_1506_ = (((min(max(_e1341.x, _e1341.y), 0f) + _e1348) - _e1337) / max(_e1356, 0.0001f));
                                        break;
                                    }
                                    phi_1506_ = ((min(max(_e1341.x, _e1341.y), 0f) + length(max(_e1341, vec2<f32>(0f, 0f)))) - _e1337);
                                    break;
                                }
                            }
                            let _e1374 = phi_1506_;
                            if (_e1220 < 0f) {
                                phi_1543_ = max((_e1276 - clamp((0.5f - _e1374), 0f, 1f)), 0f);
                                break;
                            }
                            let _e1380 = (_e1374 * _e1220);
                            let _e1381 = abs(_e1380);
                            let _e1383 = (1f + (0.3275911f * _e1381));
                            let _e1384 = (1f / _e1383);
                            let _e1397 = ((((((((((1.0614054f / _e1383) - 1.4531521f) * _e1384) + 1.4214138f) * _e1384) - 0.28449672f) * _e1384) + 0.2548296f) * _e1384) * exp((-(_e1381) * _e1381)));
                            if (_e1380 < 0f) {
                                phi_1538_ = (_e1397 - 1f);
                            } else {
                                phi_1538_ = (1f - _e1397);
                            }
                            let _e1402 = phi_1538_;
                            phi_1543_ = (_e1276 * clamp((0.5f * (1f + _e1402)), 0f, 1f));
                            break;
                        }
                    }
                    let _e1408 = phi_1543_;
                    let _e1414 = invarTEXCOORD4_1[3i];
                    phi_1801_ = (vec4<f32>(_e139.x, _e139.y, _e139.z, 1f) * (_e1414 * _e1408));
                } else {
                    switch bitcast<i32>(0u) {
                        default: {
                            if (_e1197 > 0f) {
                                phi_1560_ = _e138.zy;
                            } else {
                                phi_1560_ = _e138.wx;
                            }
                            let _e1422 = phi_1560_;
                            if (_e1201 > 0f) {
                                phi_1567_ = _e1422.x;
                            } else {
                                phi_1567_ = _e1422.y;
                            }
                            let _e1427 = phi_1567_;
                            let _e1432 = max(min(_e1427, min(_e150.x, _e150.y)), 0f);
                            let _e1436 = ((abs(_e1202) - _e150) + vec2(_e1432));
                            phi_1580_ = false;
                            local_13 = _e150.x;
                            local_14 = _e150.y;
                            if _e1214 {
                                phi_1580_ = (_e1432 > 0f);
                            }
                            let _e1439 = phi_1580_;
                            if _e1439 {
                                let _e1440 = max(_e1436, vec2<f32>(0f, 0f));
                                let _e1441 = (_e1440 * _e1440);
                                let _e1443 = sqrt(length(_e1441));
                                if (_e1443 > 0.0001f) {
                                    phi_1596_ = (length((_e1441 * _e1440)) / ((_e1443 * _e1443) * _e1443));
                                } else {
                                    phi_1596_ = 1f;
                                }
                                let _e1451 = phi_1596_;
                                phi_1613_ = (((min(max(_e1436.x, _e1436.y), 0f) + _e1443) - _e1432) / max(_e1451, 0.0001f));
                                break;
                            }
                            phi_1613_ = ((min(max(_e1436.x, _e1436.y), 0f) + length(max(_e1436, vec2<f32>(0f, 0f)))) - _e1432);
                            break;
                        }
                    }
                    let _e1469 = phi_1613_;
                    if _e1206 {
                        phi_1699_ = clamp((0.5f - _e1469), 0f, 1f);
                    } else {
                        let _e1472 = (_e1469 * _e1212);
                        let _e1473 = abs(_e1472);
                        let _e1475 = (1f + (0.3275911f * _e1473));
                        let _e1476 = (1f / _e1475);
                        let _e1489 = ((((((((((1.0614054f / _e1475) - 1.4531521f) * _e1476) + 1.4214138f) * _e1476) - 0.28449672f) * _e1476) + 0.2548296f) * _e1476) * exp((-(_e1473) * _e1473)));
                        if (_e1472 < 0f) {
                            phi_1643_ = (_e1489 - 1f);
                        } else {
                            phi_1643_ = (1f - _e1489);
                        }
                        let _e1494 = phi_1643_;
                        let _e1498 = local_13;
                        let _e1499 = (_e1498 * _e1212);
                        let _e1500 = abs(_e1499);
                        let _e1502 = (1f + (0.3275911f * _e1500));
                        let _e1503 = (1f / _e1502);
                        let _e1516 = ((((((((((1.0614054f / _e1502) - 1.4531521f) * _e1503) + 1.4214138f) * _e1503) - 0.28449672f) * _e1503) + 0.2548296f) * _e1503) * exp((-(_e1500) * _e1500)));
                        if (_e1499 < 0f) {
                            phi_1670_ = (_e1516 - 1f);
                        } else {
                            phi_1670_ = (1f - _e1516);
                        }
                        let _e1521 = phi_1670_;
                        let _e1523 = local_14;
                        let _e1524 = (_e1523 * _e1212);
                        let _e1525 = abs(_e1524);
                        let _e1527 = (1f + (0.3275911f * _e1525));
                        let _e1528 = (1f / _e1527);
                        let _e1541 = ((((((((((1.0614054f / _e1527) - 1.4531521f) * _e1528) + 1.4214138f) * _e1528) - 0.28449672f) * _e1528) + 0.2548296f) * _e1528) * exp((-(_e1525) * _e1525)));
                        if (_e1524 < 0f) {
                            phi_1695_ = (_e1541 - 1f);
                        } else {
                            phi_1695_ = (1f - _e1541);
                        }
                        let _e1546 = phi_1695_;
                        phi_1699_ = clamp(((0.5f * (1f - _e1494)) * (_e1521 * _e1546)), 0f, 1f);
                    }
                    let _e1551 = phi_1699_;
                    let _e1553 = invarTEXCOORD7_1[2i];
                    let _e1556 = max((_e150 - vec2(_e1553)), vec2<f32>(0f, 0f));
                    let _e1559 = max((_e138 - vec4(_e1553)), vec4<f32>(0f, 0f, 0f, 0f));
                    phi_1714_ = false;
                    if (_e1556.x > 0f) {
                        phi_1714_ = (_e1556.y > 0f);
                    }
                    let _e1565 = phi_1714_;
                    phi_1792_ = _e1551;
                    if _e1565 {
                        let _e1567 = (_e1202 + _e142.xy);
                        switch bitcast<i32>(0u) {
                            default: {
                                if (_e1567.x > 0f) {
                                    phi_1728_ = _e1559.zy;
                                } else {
                                    phi_1728_ = _e1559.wx;
                                }
                                let _e1574 = phi_1728_;
                                if (_e1567.y > 0f) {
                                    phi_1736_ = _e1574.x;
                                } else {
                                    phi_1736_ = _e1574.y;
                                }
                                let _e1580 = phi_1736_;
                                let _e1584 = max(min(_e1580, min(_e1556.x, _e1556.y)), 0f);
                                let _e1588 = ((abs(_e1567) - _e1556) + vec2(_e1584));
                                phi_1748_ = false;
                                if _e1214 {
                                    phi_1748_ = (_e1584 > 0f);
                                }
                                let _e1591 = phi_1748_;
                                if _e1591 {
                                    let _e1592 = max(_e1588, vec2<f32>(0f, 0f));
                                    let _e1593 = (_e1592 * _e1592);
                                    let _e1595 = sqrt(length(_e1593));
                                    if (_e1595 > 0.0001f) {
                                        phi_1764_ = (length((_e1593 * _e1592)) / ((_e1595 * _e1595) * _e1595));
                                    } else {
                                        phi_1764_ = 1f;
                                    }
                                    let _e1603 = phi_1764_;
                                    phi_1781_ = (((min(max(_e1588.x, _e1588.y), 0f) + _e1595) - _e1584) / max(_e1603, 0.0001f));
                                    break;
                                }
                                phi_1781_ = ((min(max(_e1588.x, _e1588.y), 0f) + length(max(_e1588, vec2<f32>(0f, 0f)))) - _e1584);
                                break;
                            }
                        }
                        let _e1621 = phi_1781_;
                        let _e1623 = clamp((0.5f - _e1621), 0f, 1f);
                        if _e1206 {
                            phi_1791_ = max((_e1551 - _e1623), 0f);
                        } else {
                            phi_1791_ = (_e1551 * (1f - _e1623));
                        }
                        let _e1629 = phi_1791_;
                        phi_1792_ = _e1629;
                    }
                    let _e1631 = phi_1792_;
                    let _e1637 = invarTEXCOORD4_1[3i];
                    phi_1801_ = (vec4<f32>(_e139.x, _e139.y, _e139.z, 1f) * (_e1637 * _e1631));
                }
                let _e1641 = phi_1801_;
                phi_2297_ = _e1641;
            } else {
                switch bitcast<i32>(0u) {
                    default: {
                        if (_e1197 > 0f) {
                            phi_1812_ = _e138.zy;
                        } else {
                            phi_1812_ = _e138.wx;
                        }
                        let _e1649 = phi_1812_;
                        if (_e1201 > 0f) {
                            phi_1819_ = _e1649.x;
                        } else {
                            phi_1819_ = _e1649.y;
                        }
                        let _e1654 = phi_1819_;
                        let _e1659 = max(min(_e1654, min(_e150.x, _e150.y)), 0f);
                        let _e1663 = ((abs(_e1202) - _e150) + vec2(_e1659));
                        phi_1832_ = false;
                        if ((_e147 & 32u) != 0u) {
                            phi_1832_ = (_e1659 > 0f);
                        }
                        let _e1666 = phi_1832_;
                        if _e1666 {
                            let _e1667 = max(_e1663, vec2<f32>(0f, 0f));
                            let _e1668 = (_e1667 * _e1667);
                            let _e1670 = sqrt(length(_e1668));
                            if (_e1670 > 0.0001f) {
                                phi_1848_ = (length((_e1668 * _e1667)) / ((_e1670 * _e1670) * _e1670));
                            } else {
                                phi_1848_ = 1f;
                            }
                            let _e1678 = phi_1848_;
                            phi_1865_ = (((min(max(_e1663.x, _e1663.y), 0f) + _e1670) - _e1659) / max(_e1678, 0.0001f));
                            break;
                        }
                        phi_1865_ = ((min(max(_e1663.x, _e1663.y), 0f) + length(max(_e1663, vec2<f32>(0f, 0f)))) - _e1659);
                        break;
                    }
                }
                let _e1696 = phi_1865_;
                let _e1698 = ((_e1202 + _e150) / _e149);
                if ((_e147 & 3u) == 3u) {
                    let _e1702 = invarTEXCOORD10_1[0i];
                    let _e1703 = (_e1702 & 65535u);
                    let _e1710 = ((_e1702 >> bitcast<u32>(20u)) & 3u);
                    if (_e1710 == 1u) {
                        let _e1716 = _e142.xy;
                        let _e1717 = length(_e1716);
                        if (_e1717 > 0.0001f) {
                            phi_1896_ = (_e1716 / vec2(_e1717));
                        } else {
                            phi_1896_ = vec2<f32>(0f, 1f);
                        }
                        let _e1722 = phi_1896_;
                        phi_1942_ = clamp((0.5f + (dot((_e1698 - vec2<f32>(0.5f, 0.5f)), _e1722) / (2f * max((0.5f * (abs(_e1722.x) + abs(_e1722.y))), 0.0001f)))), 0f, 1f);
                    } else {
                        if (_e1710 == 2u) {
                            phi_1941_ = clamp(length(((_e1698 - _e142.xy) * 2f)), 0f, 1f);
                        } else {
                            phi_1940_ = 0f;
                            if (_e1710 == 3u) {
                                let _e1744 = (_e1698 - _e142.xy);
                                let _e1748 = g_grad_stops.member[_e1703].p0_;
                                if ((abs(_e1744.x) + abs(_e1744.y)) > 0.000001f) {
                                    phi_1936_ = atan2(_e1744.y, _e1744.x);
                                } else {
                                    phi_1936_ = 0f;
                                }
                                let _e1757 = phi_1936_;
                                phi_1940_ = fract(((_e1757 - _e1748) * 0.15915494f));
                            }
                            let _e1762 = phi_1940_;
                            phi_1941_ = _e1762;
                        }
                        let _e1764 = phi_1941_;
                        phi_1942_ = _e1764;
                    }
                    let _e1766 = phi_1942_;
                    let _e1770 = g_grad_stops.member[_e1703].rgba8_;
                    let _e1774 = g_grad_stops.member[_e1703].pos;
                    phi_1948_ = 1u;
                    phi_1951_ = _e1774;
                    phi_1953_ = _e1770;
                    loop {
                        let _e1776 = phi_1948_;
                        let _e1778 = phi_1951_;
                        let _e1780 = phi_1953_;
                        phi_1964_ = _e1778;
                        phi_1965_ = _e1780;
                        local_15 = _e1780;
                        local_16 = _e1780;
                        local_17 = _e1780;
                        local_18 = _e1780;
                        local_19 = _e1778;
                        local_20 = _e1778;
                        local_21 = _e1778;
                        if (_e1776 < clamp(((_e1702 >> bitcast<u32>(16u)) & 15u), 2u, 8u)) {
                            let _e1782 = (_e1703 + _e1776);
                            let _e1786 = g_grad_stops.member[_e1782].rgba8_;
                            let _e1790 = g_grad_stops.member[_e1782].pos;
                            local_27 = _e1790;
                            local_28 = _e1786;
                            if (_e1766 < _e1790) {
                                phi_1964_ = _e1790;
                                phi_1965_ = _e1786;
                                break;
                            }
                            continue;
                        } else {
                            break;
                        }
                        continuing {
                            phi_1948_ = (_e1776 + 1u);
                            let _e2319 = local_27;
                            phi_1951_ = _e2319;
                            let _e2322 = local_28;
                            phi_1953_ = _e2322;
                        }
                    }
                    let _e1794 = phi_1964_;
                    let _e1796 = phi_1965_;
                    let _e1798 = local_15;
                    let _e1802 = local_16;
                    let _e1808 = local_17;
                    let _e1814 = local_18;
                    let _e1820 = (vec4<f32>(f32((_e1798 & 255u)), f32(((_e1802 >> bitcast<u32>(8u)) & 255u)), f32(((_e1808 >> bitcast<u32>(16u)) & 255u)), f32(((_e1814 >> bitcast<u32>(24u)) & 255u))) * 0.003921569f);
                    if (_e1820.x <= 0.04045f) {
                        phi_1989_ = (_e1820.x * 0.07739938f);
                    } else {
                        phi_1989_ = pow(max(((_e1820.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e1829 = phi_1989_;
                    if (_e1820.y <= 0.04045f) {
                        phi_2000_ = (_e1820.y * 0.07739938f);
                    } else {
                        phi_2000_ = pow(max(((_e1820.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e1838 = phi_2000_;
                    if (_e1820.z <= 0.04045f) {
                        phi_2011_ = (_e1820.z * 0.07739938f);
                    } else {
                        phi_2011_ = pow(max(((_e1820.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e1847 = phi_2011_;
                    let _e1849 = vec4<f32>(_e1829, _e1838, _e1847, _e1820.w);
                    let _e1865 = (vec4<f32>(f32((_e1796 & 255u)), f32(((_e1796 >> bitcast<u32>(8u)) & 255u)), f32(((_e1796 >> bitcast<u32>(16u)) & 255u)), f32(((_e1796 >> bitcast<u32>(24u)) & 255u))) * 0.003921569f);
                    if (_e1865.x <= 0.04045f) {
                        phi_2037_ = (_e1865.x * 0.07739938f);
                    } else {
                        phi_2037_ = pow(max(((_e1865.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e1874 = phi_2037_;
                    if (_e1865.y <= 0.04045f) {
                        phi_2048_ = (_e1865.y * 0.07739938f);
                    } else {
                        phi_2048_ = pow(max(((_e1865.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e1883 = phi_2048_;
                    if (_e1865.z <= 0.04045f) {
                        phi_2059_ = (_e1865.z * 0.07739938f);
                    } else {
                        phi_2059_ = pow(max(((_e1865.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e1892 = phi_2059_;
                    let _e1894 = vec4<f32>(_e1874, _e1883, _e1892, _e1865.w);
                    let _e1896 = local_19;
                    let _e1897 = (_e1794 - _e1896);
                    if (_e1897 > 0.000001f) {
                        let _e1900 = local_20;
                        phi_2072_ = clamp(((_e1766 - _e1900) / _e1897), 0f, 1f);
                    } else {
                        let _e1905 = local_21;
                        phi_2072_ = select(1f, 0f, (_e1766 < _e1905));
                    }
                    let _e1909 = phi_2072_;
                    if (((_e1702 >> bitcast<u32>(22u)) & 1u) != 0u) {
                        let _e1910 = _e1849.xyz;
                        let _e1916 = pow(max(vec3<f32>(dot(_e1910, vec3<f32>(0.41222146f, 0.53633255f, 0.051445995f)), dot(_e1910, vec3<f32>(0.2119035f, 0.6806995f, 0.10739696f)), dot(_e1910, vec3<f32>(0.08830246f, 0.28171885f, 0.6299787f))), vec3<f32>(0f, 0f, 0f)), vec3<f32>(0.33333334f, 0.33333334f, 0.33333334f));
                        let _e1921 = _e1894.xyz;
                        let _e1927 = pow(max(vec3<f32>(dot(_e1921, vec3<f32>(0.41222146f, 0.53633255f, 0.051445995f)), dot(_e1921, vec3<f32>(0.2119035f, 0.6806995f, 0.10739696f)), dot(_e1921, vec3<f32>(0.08830246f, 0.28171885f, 0.6299787f))), vec3<f32>(0f, 0f, 0f)), vec3<f32>(0.33333334f, 0.33333334f, 0.33333334f));
                        let _e1933 = mix(vec3<f32>(dot(_e1916, vec3<f32>(0.21045426f, 0.7936178f, -0.004072047f)), dot(_e1916, vec3<f32>(1.9779985f, -2.4285922f, 0.4505937f)), dot(_e1916, vec3<f32>(0.025904037f, 0.78277177f, -0.80867577f))), vec3<f32>(dot(_e1927, vec3<f32>(0.21045426f, 0.7936178f, -0.004072047f)), dot(_e1927, vec3<f32>(1.9779985f, -2.4285922f, 0.4505937f)), dot(_e1927, vec3<f32>(0.025904037f, 0.78277177f, -0.80867577f))), vec3(_e1909));
                        let _e1949 = vec3<f32>(((_e1933.x + (0.39633778f * _e1933.y)) + (0.21580376f * _e1933.z)), ((_e1933.x - (0.105561346f * _e1933.y)) - (0.06385417f * _e1933.z)), ((_e1933.x - (0.08948418f * _e1933.y)) - (1.2914855f * _e1933.z)));
                        let _e1951 = ((_e1949 * _e1949) * _e1949);
                        let _e1956 = clamp(vec3<f32>(dot(_e1951, vec3<f32>(4.0767417f, -3.3077116f, 0.23096994f)), dot(_e1951, vec3<f32>(-1.268438f, 2.6097574f, -0.34131938f)), dot(_e1951, vec3<f32>(-0.0041960864f, -0.7034186f, 1.7076147f))), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                        phi_2130_ = vec4<f32>(_e1956.x, _e1956.y, _e1956.z, mix(_e1820.w, _e1865.w, _e1909));
                    } else {
                        phi_2130_ = mix(_e1849, _e1894, vec4(_e1909));
                    }
                    let _e1965 = phi_2130_;
                    phi_2173_ = _e1965;
                    phi_2174_ = true;
                } else {
                    if ((_e147 & 1u) != 0u) {
                        let _e1968 = _e142.xy;
                        let _e1969 = length(_e1968);
                        if (_e1969 > 0.0001f) {
                            phi_2144_ = (_e1968 / vec2(_e1969));
                        } else {
                            phi_2144_ = vec2<f32>(0f, 1f);
                        }
                        let _e1974 = phi_2144_;
                        phi_2171_ = mix(_e139, _e140, vec4(clamp((0.5f + (dot((_e1698 - vec2<f32>(0.5f, 0.5f)), _e1974) / (2f * max((0.5f * (abs(_e1974.x) + abs(_e1974.y))), 0.0001f)))), 0f, 1f)));
                        phi_2172_ = true;
                    } else {
                        let _e1991 = ((_e147 & 2u) != 0u);
                        phi_2170_ = _e139;
                        if _e1991 {
                            phi_2170_ = mix(_e139, _e140, vec4(clamp(length(((_e1698 - vec2<f32>(0.5f, 0.5f)) * 2f)), 0f, 1f)));
                        }
                        let _e1999 = phi_2170_;
                        phi_2171_ = _e1999;
                        phi_2172_ = _e1991;
                    }
                    let _e2001 = phi_2171_;
                    let _e2003 = phi_2172_;
                    phi_2173_ = _e2001;
                    phi_2174_ = _e2003;
                }
                let _e2005 = phi_2173_;
                let _e2007 = phi_2174_;
                phi_2257_ = _e2005;
                if _e2007 {
                    let _e2012 = clamp(_e2005, vec4<f32>(0f, 0f, 0f, 0f), vec4<f32>(1f, 1f, 1f, 1f));
                    if (_e2012.x <= 0.0031308f) {
                        phi_2192_ = (_e2012.x * 12.92f);
                    } else {
                        phi_2192_ = ((1.055f * pow(max(_e2012.x, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e2021 = phi_2192_;
                    if (_e2012.y <= 0.0031308f) {
                        phi_2203_ = (_e2012.y * 12.92f);
                    } else {
                        phi_2203_ = ((1.055f * pow(max(_e2012.y, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e2030 = phi_2203_;
                    if (_e2012.z <= 0.0031308f) {
                        phi_2214_ = (_e2012.z * 12.92f);
                    } else {
                        phi_2214_ = ((1.055f * pow(max(_e2012.z, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e2039 = phi_2214_;
                    let _e2046 = clamp((vec4<f32>(_e2021, _e2030, _e2039, f32()).xyz + vec3(((fract((52.982918f * fract(dot(_e135, vec2<f32>(0.06711056f, 0.00583715f))))) - 0.5f) * 0.003921569f))), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                    if (_e2046.x <= 0.04045f) {
                        phi_2232_ = (_e2046.x * 0.07739938f);
                    } else {
                        phi_2232_ = pow(max(((_e2046.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e2055 = phi_2232_;
                    if (_e2046.y <= 0.04045f) {
                        phi_2243_ = (_e2046.y * 0.07739938f);
                    } else {
                        phi_2243_ = pow(max(((_e2046.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e2064 = phi_2243_;
                    if (_e2046.z <= 0.04045f) {
                        phi_2254_ = (_e2046.z * 0.07739938f);
                    } else {
                        phi_2254_ = pow(max(((_e2046.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e2073 = phi_2254_;
                    phi_2257_ = vec4<f32>(_e2055, _e2064, _e2073, _e2005.w);
                }
                let _e2077 = phi_2257_;
                let _e2079 = invarTEXCOORD7_1[2i];
                let _e2081 = invarTEXCOORD7_1[3i];
                let _e2083 = (1f / max(_e2081, 0.5f));
                let _e2086 = clamp((0.5f - (_e1696 * _e2083)), 0f, 1f);
                if (_e2079 > 0f) {
                    phi_2275_ = clamp((0.5f - ((_e1696 + _e2079) * _e2083)), 0f, 1f);
                } else {
                    phi_2275_ = _e2086;
                }
                let _e2093 = phi_2275_;
                let _e2095 = max((_e2086 - _e2093), 0f);
                let _e2101 = invarTEXCOORD6_1[3i];
                phi_2297_ = ((vec4<f32>(_e141.x, _e141.y, _e141.z, 1f) * (_e2101 * _e2095)) + ((vec4<f32>(_e2077.x, _e2077.y, _e2077.z, 1f) * _e2077.w) * (_e2093 + (_e2095 * (1f - _e2101)))));
            }
            let _e2116 = phi_2297_;
            let _e2117 = (_e2116 * _e1187);
            phi_2305_ = false;
            if ((_e147 & 2147483648u) != 0u) {
                phi_2305_ = (_e2117.w > 0.00001f);
            }
            let _e2123 = phi_2305_;
            phi_2349_ = _e2117;
            if _e2123 {
                let _e2128 = clamp((_e2117.xyz / vec3(_e2117.w)), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                if (_e2128.x <= 0.0031308f) {
                    phi_2323_ = (_e2128.x * 12.92f);
                } else {
                    phi_2323_ = ((1.055f * pow(max(_e2128.x, 0f), 0.41666666f)) - 0.055f);
                }
                let _e2137 = phi_2323_;
                if (_e2128.y <= 0.0031308f) {
                    phi_2334_ = (_e2128.y * 12.92f);
                } else {
                    phi_2334_ = ((1.055f * pow(max(_e2128.y, 0f), 0.41666666f)) - 0.055f);
                }
                let _e2146 = phi_2334_;
                if (_e2128.z <= 0.0031308f) {
                    phi_2345_ = (_e2128.z * 12.92f);
                } else {
                    phi_2345_ = ((1.055f * pow(max(_e2128.z, 0f), 0.41666666f)) - 0.055f);
                }
                let _e2155 = phi_2345_;
                let _e2157 = (vec3<f32>(_e2137, _e2146, _e2155) * _e2117.w);
                phi_2349_ = vec4<f32>(_e2157.x, _e2157.y, _e2157.z, _e2117.w);
            }
            let _e2164 = phi_2349_;
            phi_2350_ = _e2164;
            break;
        }
    }
    let _e2166 = phi_2350_;
    outvarSV_Target0_ = _e2166;
    return;
}

@fragment
fn ps_main(@location(0) invarTEXCOORD0_: vec2<f32>, @location(1) @interpolate(flat) invarTEXCOORD1_: vec4<f32>, @location(2) @interpolate(flat) invarTEXCOORD2_: vec4<f32>, @location(3) @interpolate(flat) invarTEXCOORD3_: vec4<f32>, @location(4) @interpolate(flat) invarTEXCOORD4_: vec4<f32>, @location(5) @interpolate(flat) invarTEXCOORD5_: vec4<f32>, @location(6) @interpolate(flat) invarTEXCOORD6_: vec4<f32>, @location(7) @interpolate(flat) invarTEXCOORD7_: vec4<f32>, @location(8) @interpolate(flat) invarTEXCOORD8_: vec4<u32>, @location(9) @interpolate(flat) invarTEXCOORD9_: vec2<f32>, @location(10) @interpolate(flat) invarTEXCOORD10_: vec4<u32>) -> @location(0) vec4<f32> {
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
    invarTEXCOORD10_1 = invarTEXCOORD10_;
    ps_main_1();
    let _e23 = outvarSV_Target0_;
    return _e23;
}
