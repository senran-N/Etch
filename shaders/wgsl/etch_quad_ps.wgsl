// HLSL source SHA-256 1daa0f84fbde323b5659b5a9a9eff7f1d6435d6c6e0d0e2cb093496ce0020756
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
    var phi_222_: vec2<f32>;
    var phi_262_: f32;
    var phi_266_: f32;
    var phi_267_: f32;
    var phi_268_: f32;
    var phi_274_: u32;
    var phi_277_: f32;
    var phi_279_: u32;
    var phi_290_: f32;
    var phi_291_: u32;
    var local: u32;
    var local_1: u32;
    var local_2: u32;
    var local_3: u32;
    var phi_315_: f32;
    var phi_326_: f32;
    var phi_337_: f32;
    var phi_363_: f32;
    var phi_374_: f32;
    var phi_385_: f32;
    var local_4: f32;
    var local_5: f32;
    var local_6: f32;
    var phi_398_: f32;
    var phi_456_: vec4<f32>;
    var phi_470_: vec2<f32>;
    var phi_496_: vec4<f32>;
    var phi_497_: vec4<f32>;
    var phi_498_: bool;
    var phi_499_: vec4<f32>;
    var phi_500_: bool;
    var phi_518_: f32;
    var phi_529_: f32;
    var phi_540_: f32;
    var phi_558_: f32;
    var phi_569_: f32;
    var phi_580_: f32;
    var phi_582_: vec4<f32>;
    var phi_613_: vec4<f32>;
    var phi_630_: f32;
    var phi_641_: f32;
    var phi_652_: f32;
    var phi_655_: vec4<f32>;
    var phi_676_: bool;
    var phi_692_: vec2<f32>;
    var phi_700_: f32;
    var phi_713_: bool;
    var phi_729_: f32;
    var phi_746_: f32;
    var phi_752_: f32;
    var phi_756_: f32;
    var phi_759_: f32;
    var phi_761_: u32;
    var phi_799_: vec2<f32>;
    var phi_807_: f32;
    var phi_820_: bool;
    var phi_836_: f32;
    var phi_853_: f32;
    var phi_859_: f32;
    var phi_930_: f32;
    var phi_942_: f32;
    var phi_952_: f32;
    var phi_964_: f32;
    var phi_1052_: f32;
    var phi_1078_: f32;
    var phi_1092_: f32;
    var phi_1093_: f32;
    var phi_1097_: f32;
    var phi_757_: f32;
    var phi_760_: f32;
    var local_7: f32;
    var local_8: f32;
    var phi_1153_: vec2<f32>;
    var phi_1160_: f32;
    var phi_1173_: bool;
    var phi_1189_: f32;
    var phi_1206_: f32;
    var phi_1217_: bool;
    var local_9: f32;
    var local_10: f32;
    var local_11: f32;
    var local_12: f32;
    var phi_1229_: f32;
    var phi_1237_: f32;
    var phi_1245_: f32;
    var phi_1253_: f32;
    var phi_1265_: vec2<f32>;
    var phi_1273_: f32;
    var phi_1285_: bool;
    var phi_1301_: f32;
    var phi_1318_: f32;
    var phi_1350_: f32;
    var phi_1355_: f32;
    var phi_1372_: vec2<f32>;
    var phi_1379_: f32;
    var phi_1392_: bool;
    var phi_1408_: f32;
    var phi_1425_: f32;
    var phi_1455_: f32;
    var local_13: f32;
    var phi_1482_: f32;
    var local_14: f32;
    var phi_1507_: f32;
    var phi_1511_: f32;
    var phi_1526_: bool;
    var phi_1540_: vec2<f32>;
    var phi_1548_: f32;
    var phi_1560_: bool;
    var phi_1576_: f32;
    var phi_1593_: f32;
    var phi_1603_: f32;
    var phi_1604_: f32;
    var phi_1613_: vec4<f32>;
    var phi_1624_: vec2<f32>;
    var phi_1631_: f32;
    var phi_1644_: bool;
    var phi_1660_: f32;
    var phi_1677_: f32;
    var phi_1708_: vec2<f32>;
    var phi_1748_: f32;
    var phi_1752_: f32;
    var phi_1753_: f32;
    var phi_1754_: f32;
    var phi_1760_: u32;
    var phi_1763_: f32;
    var phi_1765_: u32;
    var phi_1776_: f32;
    var phi_1777_: u32;
    var local_15: u32;
    var local_16: u32;
    var local_17: u32;
    var local_18: u32;
    var phi_1801_: f32;
    var phi_1812_: f32;
    var phi_1823_: f32;
    var phi_1849_: f32;
    var phi_1860_: f32;
    var phi_1871_: f32;
    var local_19: f32;
    var local_20: f32;
    var local_21: f32;
    var phi_1884_: f32;
    var phi_1942_: vec4<f32>;
    var phi_1956_: vec2<f32>;
    var phi_1982_: vec4<f32>;
    var phi_1983_: vec4<f32>;
    var phi_1984_: bool;
    var phi_1985_: vec4<f32>;
    var phi_1986_: bool;
    var phi_2004_: f32;
    var phi_2015_: f32;
    var phi_2026_: f32;
    var phi_2044_: f32;
    var phi_2055_: f32;
    var phi_2066_: f32;
    var phi_2069_: vec4<f32>;
    var phi_2087_: f32;
    var phi_2109_: vec4<f32>;
    var phi_2117_: bool;
    var phi_2135_: f32;
    var phi_2146_: f32;
    var phi_2157_: f32;
    var phi_2161_: vec4<f32>;
    var phi_2162_: vec4<f32>;
    var local_22: f32;
    var local_23: u32;
    var local_24: f32;
    var local_25: f32;
    var local_26: u32;
    var local_27: f32;
    var local_28: u32;

    let _e131 = invarTEXCOORD0_1;
    let _e132 = invarTEXCOORD1_1;
    let _e133 = invarTEXCOORD2_1;
    let _e134 = invarTEXCOORD3_1;
    let _e135 = invarTEXCOORD4_1;
    let _e136 = invarTEXCOORD5_1;
    let _e137 = invarTEXCOORD6_1;
    let _e138 = invarTEXCOORD7_1;
    switch bitcast<i32>(0u) {
        default: {
            let _e141 = invarTEXCOORD8_1[0i];
            let _e143 = invarTEXCOORD8_1[1i];
            let _e145 = max(_e132.zw, vec2<f32>(0.0001f, 0.0001f));
            let _e146 = (_e145 * 0.5f);
            let _e149 = (_e131 - (_e132.xy + _e146));
            if ((_e143 & 536870912u) != 0u) {
                let _e153 = ((_e149 + _e146) / _e145);
                if ((_e143 & 3u) == 3u) {
                    let _e157 = invarTEXCOORD10_1[0i];
                    let _e158 = (_e157 & 65535u);
                    let _e165 = ((_e157 >> bitcast<u32>(20u)) & 3u);
                    if (_e165 == 1u) {
                        let _e171 = _e138.xy;
                        let _e172 = length(_e171);
                        if (_e172 > 0.0001f) {
                            phi_222_ = (_e171 / vec2(_e172));
                        } else {
                            phi_222_ = vec2<f32>(0f, 1f);
                        }
                        let _e177 = phi_222_;
                        phi_268_ = clamp((0.5f + (dot((_e153 - vec2<f32>(0.5f, 0.5f)), _e177) / (2f * max((0.5f * (abs(_e177.x) + abs(_e177.y))), 0.0001f)))), 0f, 1f);
                    } else {
                        if (_e165 == 2u) {
                            phi_267_ = clamp(length(((_e153 - _e138.xy) * 2f)), 0f, 1f);
                        } else {
                            phi_266_ = 0f;
                            if (_e165 == 3u) {
                                let _e199 = (_e153 - _e138.xy);
                                let _e203 = g_grad_stops.member[_e158].p0_;
                                if ((abs(_e199.x) + abs(_e199.y)) > 0.000001f) {
                                    phi_262_ = atan2(_e199.y, _e199.x);
                                } else {
                                    phi_262_ = 0f;
                                }
                                let _e212 = phi_262_;
                                phi_266_ = fract(((_e212 - _e203) * 0.15915494f));
                            }
                            let _e217 = phi_266_;
                            phi_267_ = _e217;
                        }
                        let _e219 = phi_267_;
                        phi_268_ = _e219;
                    }
                    let _e221 = phi_268_;
                    let _e225 = g_grad_stops.member[_e158].rgba8_;
                    let _e229 = g_grad_stops.member[_e158].pos;
                    phi_274_ = 1u;
                    phi_277_ = _e229;
                    phi_279_ = _e225;
                    loop {
                        let _e231 = phi_274_;
                        let _e233 = phi_277_;
                        let _e235 = phi_279_;
                        phi_290_ = _e233;
                        phi_291_ = _e235;
                        local = _e235;
                        local_1 = _e235;
                        local_2 = _e235;
                        local_3 = _e235;
                        local_4 = _e233;
                        local_5 = _e233;
                        local_6 = _e233;
                        if (_e231 < clamp(((_e157 >> bitcast<u32>(16u)) & 15u), 2u, 8u)) {
                            let _e237 = (_e158 + _e231);
                            let _e241 = g_grad_stops.member[_e237].rgba8_;
                            let _e245 = g_grad_stops.member[_e237].pos;
                            local_22 = _e245;
                            local_23 = _e241;
                            if (_e221 < _e245) {
                                phi_290_ = _e245;
                                phi_291_ = _e241;
                                break;
                            }
                            continue;
                        } else {
                            break;
                        }
                        continuing {
                            phi_274_ = (_e231 + 1u);
                            let _e2027 = local_22;
                            phi_277_ = _e2027;
                            let _e2030 = local_23;
                            phi_279_ = _e2030;
                        }
                    }
                    let _e249 = phi_290_;
                    let _e251 = phi_291_;
                    let _e253 = local;
                    let _e257 = local_1;
                    let _e263 = local_2;
                    let _e269 = local_3;
                    let _e275 = (vec4<f32>(f32((_e253 & 255u)), f32(((_e257 >> bitcast<u32>(8u)) & 255u)), f32(((_e263 >> bitcast<u32>(16u)) & 255u)), f32(((_e269 >> bitcast<u32>(24u)) & 255u))) * 0.003921569f);
                    if (_e275.x <= 0.04045f) {
                        phi_315_ = (_e275.x * 0.07739938f);
                    } else {
                        phi_315_ = pow(max(((_e275.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e284 = phi_315_;
                    if (_e275.y <= 0.04045f) {
                        phi_326_ = (_e275.y * 0.07739938f);
                    } else {
                        phi_326_ = pow(max(((_e275.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e293 = phi_326_;
                    if (_e275.z <= 0.04045f) {
                        phi_337_ = (_e275.z * 0.07739938f);
                    } else {
                        phi_337_ = pow(max(((_e275.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e302 = phi_337_;
                    let _e304 = vec4<f32>(_e284, _e293, _e302, _e275.w);
                    let _e320 = (vec4<f32>(f32((_e251 & 255u)), f32(((_e251 >> bitcast<u32>(8u)) & 255u)), f32(((_e251 >> bitcast<u32>(16u)) & 255u)), f32(((_e251 >> bitcast<u32>(24u)) & 255u))) * 0.003921569f);
                    if (_e320.x <= 0.04045f) {
                        phi_363_ = (_e320.x * 0.07739938f);
                    } else {
                        phi_363_ = pow(max(((_e320.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e329 = phi_363_;
                    if (_e320.y <= 0.04045f) {
                        phi_374_ = (_e320.y * 0.07739938f);
                    } else {
                        phi_374_ = pow(max(((_e320.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e338 = phi_374_;
                    if (_e320.z <= 0.04045f) {
                        phi_385_ = (_e320.z * 0.07739938f);
                    } else {
                        phi_385_ = pow(max(((_e320.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e347 = phi_385_;
                    let _e349 = vec4<f32>(_e329, _e338, _e347, _e320.w);
                    let _e351 = local_4;
                    let _e352 = (_e249 - _e351);
                    if (_e352 > 0.000001f) {
                        let _e355 = local_5;
                        phi_398_ = clamp(((_e221 - _e355) / _e352), 0f, 1f);
                    } else {
                        let _e360 = local_6;
                        phi_398_ = select(1f, 0f, (_e221 < _e360));
                    }
                    let _e364 = phi_398_;
                    if (((_e157 >> bitcast<u32>(22u)) & 1u) != 0u) {
                        let _e365 = _e304.xyz;
                        let _e371 = pow(max(vec3<f32>(dot(_e365, vec3<f32>(0.41222146f, 0.53633255f, 0.051445995f)), dot(_e365, vec3<f32>(0.2119035f, 0.6806995f, 0.10739696f)), dot(_e365, vec3<f32>(0.08830246f, 0.28171885f, 0.6299787f))), vec3<f32>(0f, 0f, 0f)), vec3<f32>(0.33333334f, 0.33333334f, 0.33333334f));
                        let _e376 = _e349.xyz;
                        let _e382 = pow(max(vec3<f32>(dot(_e376, vec3<f32>(0.41222146f, 0.53633255f, 0.051445995f)), dot(_e376, vec3<f32>(0.2119035f, 0.6806995f, 0.10739696f)), dot(_e376, vec3<f32>(0.08830246f, 0.28171885f, 0.6299787f))), vec3<f32>(0f, 0f, 0f)), vec3<f32>(0.33333334f, 0.33333334f, 0.33333334f));
                        let _e388 = mix(vec3<f32>(dot(_e371, vec3<f32>(0.21045426f, 0.7936178f, -0.004072047f)), dot(_e371, vec3<f32>(1.9779985f, -2.4285922f, 0.4505937f)), dot(_e371, vec3<f32>(0.025904037f, 0.78277177f, -0.80867577f))), vec3<f32>(dot(_e382, vec3<f32>(0.21045426f, 0.7936178f, -0.004072047f)), dot(_e382, vec3<f32>(1.9779985f, -2.4285922f, 0.4505937f)), dot(_e382, vec3<f32>(0.025904037f, 0.78277177f, -0.80867577f))), vec3(_e364));
                        let _e404 = vec3<f32>(((_e388.x + (0.39633778f * _e388.y)) + (0.21580376f * _e388.z)), ((_e388.x - (0.105561346f * _e388.y)) - (0.06385417f * _e388.z)), ((_e388.x - (0.08948418f * _e388.y)) - (1.2914855f * _e388.z)));
                        let _e406 = ((_e404 * _e404) * _e404);
                        let _e411 = clamp(vec3<f32>(dot(_e406, vec3<f32>(4.0767417f, -3.3077116f, 0.23096994f)), dot(_e406, vec3<f32>(-1.268438f, 2.6097574f, -0.34131938f)), dot(_e406, vec3<f32>(-0.0041960864f, -0.7034186f, 1.7076147f))), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                        phi_456_ = vec4<f32>(_e411.x, _e411.y, _e411.z, mix(_e275.w, _e320.w, _e364));
                    } else {
                        phi_456_ = mix(_e304, _e349, vec4(_e364));
                    }
                    let _e420 = phi_456_;
                    phi_499_ = _e420;
                    phi_500_ = true;
                } else {
                    if ((_e143 & 1u) != 0u) {
                        let _e423 = _e138.xy;
                        let _e424 = length(_e423);
                        if (_e424 > 0.0001f) {
                            phi_470_ = (_e423 / vec2(_e424));
                        } else {
                            phi_470_ = vec2<f32>(0f, 1f);
                        }
                        let _e429 = phi_470_;
                        phi_497_ = mix(_e135, _e136, vec4(clamp((0.5f + (dot((_e153 - vec2<f32>(0.5f, 0.5f)), _e429) / (2f * max((0.5f * (abs(_e429.x) + abs(_e429.y))), 0.0001f)))), 0f, 1f)));
                        phi_498_ = true;
                    } else {
                        let _e446 = ((_e143 & 2u) != 0u);
                        phi_496_ = _e135;
                        if _e446 {
                            phi_496_ = mix(_e135, _e136, vec4(clamp(length(((_e153 - vec2<f32>(0.5f, 0.5f)) * 2f)), 0f, 1f)));
                        }
                        let _e454 = phi_496_;
                        phi_497_ = _e454;
                        phi_498_ = _e446;
                    }
                    let _e456 = phi_497_;
                    let _e458 = phi_498_;
                    phi_499_ = _e456;
                    phi_500_ = _e458;
                }
                let _e460 = phi_499_;
                let _e462 = phi_500_;
                phi_582_ = _e460;
                if _e462 {
                    let _e467 = clamp(_e460, vec4<f32>(0f, 0f, 0f, 0f), vec4<f32>(1f, 1f, 1f, 1f));
                    if (_e467.x <= 0.0031308f) {
                        phi_518_ = (_e467.x * 12.92f);
                    } else {
                        phi_518_ = ((1.055f * pow(max(_e467.x, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e476 = phi_518_;
                    if (_e467.y <= 0.0031308f) {
                        phi_529_ = (_e467.y * 12.92f);
                    } else {
                        phi_529_ = ((1.055f * pow(max(_e467.y, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e485 = phi_529_;
                    if (_e467.z <= 0.0031308f) {
                        phi_540_ = (_e467.z * 12.92f);
                    } else {
                        phi_540_ = ((1.055f * pow(max(_e467.z, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e494 = phi_540_;
                    let _e501 = clamp((vec4<f32>(_e476, _e485, _e494, f32()).xyz + vec3(((fract((52.982918f * fract(dot(_e131, vec2<f32>(0.06711056f, 0.00583715f))))) - 0.5f) * 0.003921569f))), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                    if (_e501.x <= 0.04045f) {
                        phi_558_ = (_e501.x * 0.07739938f);
                    } else {
                        phi_558_ = pow(max(((_e501.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e510 = phi_558_;
                    if (_e501.y <= 0.04045f) {
                        phi_569_ = (_e501.y * 0.07739938f);
                    } else {
                        phi_569_ = pow(max(((_e501.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e519 = phi_569_;
                    if (_e501.z <= 0.04045f) {
                        phi_580_ = (_e501.z * 0.07739938f);
                    } else {
                        phi_580_ = pow(max(((_e501.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e528 = phi_580_;
                    phi_582_ = vec4<f32>(_e510, _e519, _e528, f32());
                }
                let _e531 = phi_582_;
                let _e533 = invarTEXCOORD7_1[2i];
                let _e537 = vec4<f32>(_e531.x, _e531.y, _e531.z, 1f);
                phi_613_ = _e537;
                if (_e533 > 0f) {
                    let _e540 = (abs(_e149) - _e146);
                    let _e553 = invarTEXCOORD6_1[3i];
                    let _e555 = (vec4<f32>(_e137.x, _e137.y, _e137.z, 1f) * (_e553 * (1f - clamp((0.5f - (max(_e540.x, _e540.y) + _e533)), 0f, 1f))));
                    phi_613_ = (_e555 + (_e537 * (1f - _e555.w)));
                }
                let _e561 = phi_613_;
                phi_655_ = _e561;
                if ((_e143 & 2147483648u) != 0u) {
                    let _e565 = clamp(_e561.xyz, vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                    if (_e565.x <= 0.0031308f) {
                        phi_630_ = (_e565.x * 12.92f);
                    } else {
                        phi_630_ = ((1.055f * pow(max(_e565.x, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e574 = phi_630_;
                    if (_e565.y <= 0.0031308f) {
                        phi_641_ = (_e565.y * 12.92f);
                    } else {
                        phi_641_ = ((1.055f * pow(max(_e565.y, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e583 = phi_641_;
                    if (_e565.z <= 0.0031308f) {
                        phi_652_ = (_e565.z * 12.92f);
                    } else {
                        phi_652_ = ((1.055f * pow(max(_e565.z, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e592 = phi_652_;
                    let _e593 = vec3<f32>(_e574, _e583, _e592);
                    phi_655_ = vec4<f32>(_e593.x, _e593.y, _e593.z, _e561.w);
                }
                let _e600 = phi_655_;
                phi_2162_ = _e600;
                break;
            }
            let _e602 = invarTEXCOORD8_1[3i];
            let _e603 = bitcast<f32>(_e602);
            let _e607 = invarTEXCOORD8_1[2i];
            let _e608 = _e133.zw;
            let _e609 = _e133.xy;
            let _e612 = (max((_e608 - _e609), vec2<f32>(0f, 0f)) * 0.5f);
            let _e615 = (_e131 - ((_e609 + _e608) * 0.5f));
            phi_676_ = false;
            if ((_e143 & 4u) != 0u) {
                phi_676_ = (_e603 != 0f);
            }
            let _e618 = phi_676_;
            if _e618 {
                let _e620 = vec4(abs(_e603));
                switch bitcast<i32>(0u) {
                    default: {
                        if (_e615.x > 0f) {
                            phi_692_ = _e620.zy;
                        } else {
                            phi_692_ = _e620.wx;
                        }
                        let _e628 = phi_692_;
                        if (_e615.y > 0f) {
                            phi_700_ = _e628.x;
                        } else {
                            phi_700_ = _e628.y;
                        }
                        let _e634 = phi_700_;
                        let _e639 = max(min(_e634, min(_e612.x, _e612.y)), 0f);
                        let _e643 = ((abs(_e615) - _e612) + vec2(_e639));
                        phi_713_ = false;
                        if (_e603 < 0f) {
                            phi_713_ = (_e639 > 0f);
                        }
                        let _e646 = phi_713_;
                        if _e646 {
                            let _e647 = max(_e643, vec2<f32>(0f, 0f));
                            let _e648 = (_e647 * _e647);
                            let _e650 = sqrt(length(_e648));
                            if (_e650 > 0.0001f) {
                                phi_729_ = (length((_e648 * _e647)) / ((_e650 * _e650) * _e650));
                            } else {
                                phi_729_ = 1f;
                            }
                            let _e658 = phi_729_;
                            phi_746_ = (((min(max(_e643.x, _e643.y), 0f) + _e650) - _e639) / max(_e658, 0.0001f));
                            break;
                        }
                        phi_746_ = ((min(max(_e643.x, _e643.y), 0f) + length(max(_e643, vec2<f32>(0f, 0f)))) - _e639);
                        break;
                    }
                }
                let _e676 = phi_746_;
                phi_752_ = _e676;
            } else {
                let _e678 = (abs(_e615) - _e612);
                phi_752_ = max(_e678.x, _e678.y);
            }
            let _e683 = phi_752_;
            phi_756_ = 1f;
            phi_759_ = clamp((0.5f - _e683), 0f, 1f);
            phi_761_ = _e607;
            loop {
                let _e687 = phi_756_;
                let _e689 = phi_759_;
                let _e691 = phi_761_;
                local_7 = _e689;
                local_8 = _e687;
                if (_e691 != 0u) {
                    let _e696 = g_clip_shapes.member[_e691].bounds;
                    let _e700 = g_clip_shapes.member[_e691].radii;
                    let _e704 = g_clip_shapes.member[_e691].meta_;
                    let _e708 = g_clip_shapes.member[_e691].mask_params;
                    let _e712 = ((_e704.y >> bitcast<u32>(1u)) & 7u);
                    let _e714 = ((_e704.y & 16u) != 0u);
                    if (_e712 == 0u) {
                        let _e717 = (_e696.zw * 0.5f);
                        let _e720 = ((_e131 - _e696.xy) - _e717);
                        switch bitcast<i32>(0u) {
                            default: {
                                if (_e720.x > 0f) {
                                    phi_799_ = _e700.zy;
                                } else {
                                    phi_799_ = _e700.wx;
                                }
                                let _e729 = phi_799_;
                                if (_e720.y > 0f) {
                                    phi_807_ = _e729.x;
                                } else {
                                    phi_807_ = _e729.y;
                                }
                                let _e735 = phi_807_;
                                let _e740 = max(min(_e735, min(_e717.x, _e717.y)), 0f);
                                let _e744 = ((abs(_e720) - _e717) + vec2(_e740));
                                phi_820_ = false;
                                if ((_e704.y & 1u) != 0u) {
                                    phi_820_ = (_e740 > 0f);
                                }
                                let _e747 = phi_820_;
                                if _e747 {
                                    let _e748 = max(_e744, vec2<f32>(0f, 0f));
                                    let _e749 = (_e748 * _e748);
                                    let _e751 = sqrt(length(_e749));
                                    if (_e751 > 0.0001f) {
                                        phi_836_ = (length((_e749 * _e748)) / ((_e751 * _e751) * _e751));
                                    } else {
                                        phi_836_ = 1f;
                                    }
                                    let _e759 = phi_836_;
                                    phi_853_ = (((min(max(_e744.x, _e744.y), 0f) + _e751) - _e740) / max(_e759, 0.0001f));
                                    break;
                                }
                                phi_853_ = ((min(max(_e744.x, _e744.y), 0f) + length(max(_e744, vec2<f32>(0f, 0f)))) - _e740);
                                break;
                            }
                        }
                        let _e777 = phi_853_;
                        let _e779 = clamp((0.5f - _e777), 0f, 1f);
                        phi_859_ = _e779;
                        if _e714 {
                            phi_859_ = (1f - _e779);
                        }
                        let _e782 = phi_859_;
                        let _e800 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e704.z & 65535u)).x), ((((_e704.z & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e704.z & 1023u) << bitcast<u32>(13u))), ((_e704.z & 32767u) > 31744u)));
                        let _e802 = (_e704.z >> bitcast<u32>(16u));
                        let _e818 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e802 & 65535u)).x), ((((_e802 & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e802 & 1023u) << bitcast<u32>(13u))), ((_e802 & 32767u) > 31744u)));
                        let _e835 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e704.w & 65535u)).x), ((((_e704.w & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e704.w & 1023u) << bitcast<u32>(13u))), ((_e704.w & 32767u) > 31744u)));
                        let _e837 = (_e704.w >> bitcast<u32>(16u));
                        let _e853 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e837 & 65535u)).x), ((((_e837 & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e837 & 1023u) << bitcast<u32>(13u))), ((_e837 & 32767u) > 31744u)));
                        phi_930_ = _e687;
                        if (_e800 > 0f) {
                            let _e856 = invarTEXCOORD0_1[1i];
                            phi_930_ = (_e687 * smoothstep(0f, _e800, (_e856 - _e696.y)));
                        }
                        let _e862 = phi_930_;
                        phi_942_ = _e862;
                        if (_e818 > 0f) {
                            let _e868 = invarTEXCOORD0_1[1i];
                            phi_942_ = (_e862 * smoothstep(0f, _e818, ((_e696.y + _e696.w) - _e868)));
                        }
                        let _e873 = phi_942_;
                        phi_952_ = _e873;
                        if (_e835 > 0f) {
                            let _e876 = invarTEXCOORD0_1[0i];
                            phi_952_ = (_e873 * smoothstep(0f, _e835, (_e876 - _e696.x)));
                        }
                        let _e882 = phi_952_;
                        phi_964_ = _e882;
                        if (_e853 > 0f) {
                            let _e888 = invarTEXCOORD0_1[0i];
                            phi_964_ = (_e882 * smoothstep(0f, _e853, ((_e696.x + _e696.z) - _e888)));
                        }
                        let _e893 = phi_964_;
                        phi_757_ = _e893;
                        phi_760_ = min(_e689, _e782);
                    } else {
                        let _e912 = (_e704.z >> bitcast<u32>(16u));
                        let _e945 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e704.w & 65535u)).x), ((((_e704.w & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e704.w & 1023u) << bitcast<u32>(13u))), ((_e704.w & 32767u) > 31744u)));
                        let _e947 = (_e704.w >> bitcast<u32>(16u));
                        let _e963 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e947 & 65535u)).x), ((((_e947 & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e947 & 1023u) << bitcast<u32>(13u))), ((_e947 & 32767u) > 31744u)));
                        if (_e712 == 1u) {
                            let _e971 = clamp(((dot(_e131, _e708.xy) - _e708.z) * _e708.w), 0f, 1f);
                            switch bitcast<i32>(0u) {
                                default: {
                                    let _e973 = (_e963 - _e945);
                                    if (abs(_e973) > 0.00001f) {
                                        let _e978 = clamp(((_e971 - _e945) / _e973), 0f, 1f);
                                        phi_1052_ = ((_e978 * _e978) * (3f - (2f * _e978)));
                                        break;
                                    }
                                    phi_1052_ = select(0f, 1f, (_e971 >= _e945));
                                    break;
                                }
                            }
                            let _e986 = phi_1052_;
                            phi_1093_ = _e986;
                        } else {
                            if (_e712 == 2u) {
                                let _e992 = length(((_e131 - _e708.xy) * _e708.zw));
                                switch bitcast<i32>(0u) {
                                    default: {
                                        let _e994 = (_e963 - _e945);
                                        if (abs(_e994) > 0.00001f) {
                                            let _e999 = clamp(((_e992 - _e945) / _e994), 0f, 1f);
                                            phi_1078_ = ((_e999 * _e999) * (3f - (2f * _e999)));
                                            break;
                                        }
                                        phi_1078_ = select(0f, 1f, (_e992 >= _e945));
                                        break;
                                    }
                                }
                                let _e1007 = phi_1078_;
                                phi_1092_ = _e1007;
                            } else {
                                let _e1017 = textureSampleLevel(g_mask_tex, g_mask_smp, mix(_e708.xy, _e708.zw, clamp(((_e131 - _e696.xy) / max(_e696.zw, vec2<f32>(0.0001f, 0.0001f))), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f))), 0f);
                                phi_1092_ = (1f - _e1017.w);
                            }
                            let _e1021 = phi_1092_;
                            phi_1093_ = _e1021;
                        }
                        let _e1023 = phi_1093_;
                        phi_1097_ = _e1023;
                        if _e714 {
                            phi_1097_ = (1f - _e1023);
                        }
                        let _e1026 = phi_1097_;
                        phi_757_ = (_e687 * clamp(mix(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e704.z & 65535u)).x), ((((_e704.z & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e704.z & 1023u) << bitcast<u32>(13u))), ((_e704.z & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e912 & 65535u)).x), ((((_e912 & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e912 & 1023u) << bitcast<u32>(13u))), ((_e912 & 32767u) > 31744u))), _e1026), 0f, 1f));
                        phi_760_ = _e689;
                    }
                    let _e1031 = phi_757_;
                    let _e1033 = phi_760_;
                    local_24 = _e1031;
                    local_25 = _e1033;
                    local_26 = _e704.x;
                    continue;
                } else {
                    break;
                }
                continuing {
                    let _e2075 = local_24;
                    phi_756_ = _e2075;
                    let _e2078 = local_25;
                    phi_759_ = _e2078;
                    let _e2081 = local_26;
                    phi_761_ = _e2081;
                }
            }
            let _e1036 = local_7;
            let _e1038 = local_8;
            let _e1039 = (_e1036 * _e1038);
            if (_e1039 <= 0f) {
                phi_2162_ = vec4<f32>(0f, 0f, 0f, 0f);
                break;
            }
            let _e1042 = invarTEXCOORD9_1[0i];
            let _e1046 = invarTEXCOORD9_1[1i];
            let _e1049 = ((_e1042 * _e149.x) + (_e1046 * _e149.y));
            let _e1053 = ((-(_e1046) * _e149.x) + (_e1042 * _e149.y));
            let _e1054 = vec2<f32>(_e1049, _e1053);
            if (_e141 == 1u) {
                let _e1057 = invarTEXCOORD7_1[3i];
                let _e1058 = (_e1057 <= 0.001f);
                let _e1064 = (1f / max((max((max(_e1057, 1f) * 0.5f), 0.5f) * 1.4142135f), 0.5f));
                let _e1066 = ((_e143 & 32u) != 0u);
                if ((_e143 & 1u) != 0u) {
                    let _e1071 = invarTEXCOORD7_1[2i];
                    let _e1072 = select(_e1064, -1f, _e1058);
                    switch bitcast<i32>(0u) {
                        default: {
                            switch bitcast<i32>(0u) {
                                default: {
                                    if (_e1049 > 0f) {
                                        phi_1153_ = _e134.zy;
                                    } else {
                                        phi_1153_ = _e134.wx;
                                    }
                                    let _e1079 = phi_1153_;
                                    if (_e1053 > 0f) {
                                        phi_1160_ = _e1079.x;
                                    } else {
                                        phi_1160_ = _e1079.y;
                                    }
                                    let _e1084 = phi_1160_;
                                    let _e1087 = min(_e146.x, _e146.y);
                                    let _e1089 = max(min(_e1084, _e1087), 0f);
                                    let _e1093 = ((abs(_e1054) - _e146) + vec2(_e1089));
                                    phi_1173_ = false;
                                    local_9 = _e1087;
                                    local_10 = _e1087;
                                    local_11 = _e1087;
                                    local_12 = _e1087;
                                    if _e1066 {
                                        phi_1173_ = (_e1089 > 0f);
                                    }
                                    let _e1096 = phi_1173_;
                                    if _e1096 {
                                        let _e1097 = max(_e1093, vec2<f32>(0f, 0f));
                                        let _e1098 = (_e1097 * _e1097);
                                        let _e1100 = sqrt(length(_e1098));
                                        if (_e1100 > 0.0001f) {
                                            phi_1189_ = (length((_e1098 * _e1097)) / ((_e1100 * _e1100) * _e1100));
                                        } else {
                                            phi_1189_ = 1f;
                                        }
                                        let _e1108 = phi_1189_;
                                        phi_1206_ = (((min(max(_e1093.x, _e1093.y), 0f) + _e1100) - _e1089) / max(_e1108, 0.0001f));
                                        break;
                                    }
                                    phi_1206_ = ((min(max(_e1093.x, _e1093.y), 0f) + length(max(_e1093, vec2<f32>(0f, 0f)))) - _e1089);
                                    break;
                                }
                            }
                            let _e1126 = phi_1206_;
                            let _e1128 = clamp((0.5f - _e1126), 0f, 1f);
                            let _e1130 = (_e146 - vec2(_e1071));
                            phi_1217_ = true;
                            if (_e1130.x > 0f) {
                                phi_1217_ = (_e1130.y <= 0f);
                            }
                            let _e1136 = phi_1217_;
                            if _e1136 {
                                phi_1355_ = _e1128;
                                break;
                            }
                            let _e1138 = local_9;
                            let _e1140 = local_10;
                            let _e1142 = local_11;
                            let _e1144 = local_12;
                            let _e1146 = min(_e134, vec4<f32>(_e1138, _e1140, _e1142, _e1144));
                            if (_e1146.x > 0f) {
                                phi_1229_ = max((_e1146.x - _e1071), 0f);
                            } else {
                                phi_1229_ = 0f;
                            }
                            let _e1152 = phi_1229_;
                            if (_e1146.y > 0f) {
                                phi_1237_ = max((_e1146.y - _e1071), 0f);
                            } else {
                                phi_1237_ = 0f;
                            }
                            let _e1158 = phi_1237_;
                            if (_e1146.z > 0f) {
                                phi_1245_ = max((_e1146.z - _e1071), 0f);
                            } else {
                                phi_1245_ = 0f;
                            }
                            let _e1164 = phi_1245_;
                            if (_e1146.w > 0f) {
                                phi_1253_ = max((_e1146.w - _e1071), 0f);
                            } else {
                                phi_1253_ = 0f;
                            }
                            let _e1170 = phi_1253_;
                            let _e1171 = vec4<f32>(_e1152, _e1158, _e1164, _e1170);
                            let _e1172 = (_e1054 - _e138.xy);
                            switch bitcast<i32>(0u) {
                                default: {
                                    if (_e1172.x > 0f) {
                                        phi_1265_ = _e1171.zy;
                                    } else {
                                        phi_1265_ = _e1171.wx;
                                    }
                                    let _e1179 = phi_1265_;
                                    if (_e1172.y > 0f) {
                                        phi_1273_ = _e1179.x;
                                    } else {
                                        phi_1273_ = _e1179.y;
                                    }
                                    let _e1185 = phi_1273_;
                                    let _e1189 = max(min(_e1185, min(_e1130.x, _e1130.y)), 0f);
                                    let _e1193 = ((abs(_e1172) - _e1130) + vec2(_e1189));
                                    phi_1285_ = false;
                                    if _e1066 {
                                        phi_1285_ = (_e1189 > 0f);
                                    }
                                    let _e1196 = phi_1285_;
                                    if _e1196 {
                                        let _e1197 = max(_e1193, vec2<f32>(0f, 0f));
                                        let _e1198 = (_e1197 * _e1197);
                                        let _e1200 = sqrt(length(_e1198));
                                        if (_e1200 > 0.0001f) {
                                            phi_1301_ = (length((_e1198 * _e1197)) / ((_e1200 * _e1200) * _e1200));
                                        } else {
                                            phi_1301_ = 1f;
                                        }
                                        let _e1208 = phi_1301_;
                                        phi_1318_ = (((min(max(_e1193.x, _e1193.y), 0f) + _e1200) - _e1189) / max(_e1208, 0.0001f));
                                        break;
                                    }
                                    phi_1318_ = ((min(max(_e1193.x, _e1193.y), 0f) + length(max(_e1193, vec2<f32>(0f, 0f)))) - _e1189);
                                    break;
                                }
                            }
                            let _e1226 = phi_1318_;
                            if (_e1072 < 0f) {
                                phi_1355_ = max((_e1128 - clamp((0.5f - _e1226), 0f, 1f)), 0f);
                                break;
                            }
                            let _e1232 = (_e1226 * _e1072);
                            let _e1233 = abs(_e1232);
                            let _e1235 = (1f + (0.3275911f * _e1233));
                            let _e1236 = (1f / _e1235);
                            let _e1249 = ((((((((((1.0614054f / _e1235) - 1.4531521f) * _e1236) + 1.4214138f) * _e1236) - 0.28449672f) * _e1236) + 0.2548296f) * _e1236) * exp((-(_e1233) * _e1233)));
                            if (_e1232 < 0f) {
                                phi_1350_ = (_e1249 - 1f);
                            } else {
                                phi_1350_ = (1f - _e1249);
                            }
                            let _e1254 = phi_1350_;
                            phi_1355_ = (_e1128 * clamp((0.5f * (1f + _e1254)), 0f, 1f));
                            break;
                        }
                    }
                    let _e1260 = phi_1355_;
                    let _e1266 = invarTEXCOORD4_1[3i];
                    phi_1613_ = (vec4<f32>(_e135.x, _e135.y, _e135.z, 1f) * (_e1266 * _e1260));
                } else {
                    switch bitcast<i32>(0u) {
                        default: {
                            if (_e1049 > 0f) {
                                phi_1372_ = _e134.zy;
                            } else {
                                phi_1372_ = _e134.wx;
                            }
                            let _e1274 = phi_1372_;
                            if (_e1053 > 0f) {
                                phi_1379_ = _e1274.x;
                            } else {
                                phi_1379_ = _e1274.y;
                            }
                            let _e1279 = phi_1379_;
                            let _e1284 = max(min(_e1279, min(_e146.x, _e146.y)), 0f);
                            let _e1288 = ((abs(_e1054) - _e146) + vec2(_e1284));
                            phi_1392_ = false;
                            local_13 = _e146.x;
                            local_14 = _e146.y;
                            if _e1066 {
                                phi_1392_ = (_e1284 > 0f);
                            }
                            let _e1291 = phi_1392_;
                            if _e1291 {
                                let _e1292 = max(_e1288, vec2<f32>(0f, 0f));
                                let _e1293 = (_e1292 * _e1292);
                                let _e1295 = sqrt(length(_e1293));
                                if (_e1295 > 0.0001f) {
                                    phi_1408_ = (length((_e1293 * _e1292)) / ((_e1295 * _e1295) * _e1295));
                                } else {
                                    phi_1408_ = 1f;
                                }
                                let _e1303 = phi_1408_;
                                phi_1425_ = (((min(max(_e1288.x, _e1288.y), 0f) + _e1295) - _e1284) / max(_e1303, 0.0001f));
                                break;
                            }
                            phi_1425_ = ((min(max(_e1288.x, _e1288.y), 0f) + length(max(_e1288, vec2<f32>(0f, 0f)))) - _e1284);
                            break;
                        }
                    }
                    let _e1321 = phi_1425_;
                    if _e1058 {
                        phi_1511_ = clamp((0.5f - _e1321), 0f, 1f);
                    } else {
                        let _e1324 = (_e1321 * _e1064);
                        let _e1325 = abs(_e1324);
                        let _e1327 = (1f + (0.3275911f * _e1325));
                        let _e1328 = (1f / _e1327);
                        let _e1341 = ((((((((((1.0614054f / _e1327) - 1.4531521f) * _e1328) + 1.4214138f) * _e1328) - 0.28449672f) * _e1328) + 0.2548296f) * _e1328) * exp((-(_e1325) * _e1325)));
                        if (_e1324 < 0f) {
                            phi_1455_ = (_e1341 - 1f);
                        } else {
                            phi_1455_ = (1f - _e1341);
                        }
                        let _e1346 = phi_1455_;
                        let _e1350 = local_13;
                        let _e1351 = (_e1350 * _e1064);
                        let _e1352 = abs(_e1351);
                        let _e1354 = (1f + (0.3275911f * _e1352));
                        let _e1355 = (1f / _e1354);
                        let _e1368 = ((((((((((1.0614054f / _e1354) - 1.4531521f) * _e1355) + 1.4214138f) * _e1355) - 0.28449672f) * _e1355) + 0.2548296f) * _e1355) * exp((-(_e1352) * _e1352)));
                        if (_e1351 < 0f) {
                            phi_1482_ = (_e1368 - 1f);
                        } else {
                            phi_1482_ = (1f - _e1368);
                        }
                        let _e1373 = phi_1482_;
                        let _e1375 = local_14;
                        let _e1376 = (_e1375 * _e1064);
                        let _e1377 = abs(_e1376);
                        let _e1379 = (1f + (0.3275911f * _e1377));
                        let _e1380 = (1f / _e1379);
                        let _e1393 = ((((((((((1.0614054f / _e1379) - 1.4531521f) * _e1380) + 1.4214138f) * _e1380) - 0.28449672f) * _e1380) + 0.2548296f) * _e1380) * exp((-(_e1377) * _e1377)));
                        if (_e1376 < 0f) {
                            phi_1507_ = (_e1393 - 1f);
                        } else {
                            phi_1507_ = (1f - _e1393);
                        }
                        let _e1398 = phi_1507_;
                        phi_1511_ = clamp(((0.5f * (1f - _e1346)) * (_e1373 * _e1398)), 0f, 1f);
                    }
                    let _e1403 = phi_1511_;
                    let _e1405 = invarTEXCOORD7_1[2i];
                    let _e1408 = max((_e146 - vec2(_e1405)), vec2<f32>(0f, 0f));
                    let _e1411 = max((_e134 - vec4(_e1405)), vec4<f32>(0f, 0f, 0f, 0f));
                    phi_1526_ = false;
                    if (_e1408.x > 0f) {
                        phi_1526_ = (_e1408.y > 0f);
                    }
                    let _e1417 = phi_1526_;
                    phi_1604_ = _e1403;
                    if _e1417 {
                        let _e1419 = (_e1054 + _e138.xy);
                        switch bitcast<i32>(0u) {
                            default: {
                                if (_e1419.x > 0f) {
                                    phi_1540_ = _e1411.zy;
                                } else {
                                    phi_1540_ = _e1411.wx;
                                }
                                let _e1426 = phi_1540_;
                                if (_e1419.y > 0f) {
                                    phi_1548_ = _e1426.x;
                                } else {
                                    phi_1548_ = _e1426.y;
                                }
                                let _e1432 = phi_1548_;
                                let _e1436 = max(min(_e1432, min(_e1408.x, _e1408.y)), 0f);
                                let _e1440 = ((abs(_e1419) - _e1408) + vec2(_e1436));
                                phi_1560_ = false;
                                if _e1066 {
                                    phi_1560_ = (_e1436 > 0f);
                                }
                                let _e1443 = phi_1560_;
                                if _e1443 {
                                    let _e1444 = max(_e1440, vec2<f32>(0f, 0f));
                                    let _e1445 = (_e1444 * _e1444);
                                    let _e1447 = sqrt(length(_e1445));
                                    if (_e1447 > 0.0001f) {
                                        phi_1576_ = (length((_e1445 * _e1444)) / ((_e1447 * _e1447) * _e1447));
                                    } else {
                                        phi_1576_ = 1f;
                                    }
                                    let _e1455 = phi_1576_;
                                    phi_1593_ = (((min(max(_e1440.x, _e1440.y), 0f) + _e1447) - _e1436) / max(_e1455, 0.0001f));
                                    break;
                                }
                                phi_1593_ = ((min(max(_e1440.x, _e1440.y), 0f) + length(max(_e1440, vec2<f32>(0f, 0f)))) - _e1436);
                                break;
                            }
                        }
                        let _e1473 = phi_1593_;
                        let _e1475 = clamp((0.5f - _e1473), 0f, 1f);
                        if _e1058 {
                            phi_1603_ = max((_e1403 - _e1475), 0f);
                        } else {
                            phi_1603_ = (_e1403 * (1f - _e1475));
                        }
                        let _e1481 = phi_1603_;
                        phi_1604_ = _e1481;
                    }
                    let _e1483 = phi_1604_;
                    let _e1489 = invarTEXCOORD4_1[3i];
                    phi_1613_ = (vec4<f32>(_e135.x, _e135.y, _e135.z, 1f) * (_e1489 * _e1483));
                }
                let _e1493 = phi_1613_;
                phi_2109_ = _e1493;
            } else {
                switch bitcast<i32>(0u) {
                    default: {
                        if (_e1049 > 0f) {
                            phi_1624_ = _e134.zy;
                        } else {
                            phi_1624_ = _e134.wx;
                        }
                        let _e1501 = phi_1624_;
                        if (_e1053 > 0f) {
                            phi_1631_ = _e1501.x;
                        } else {
                            phi_1631_ = _e1501.y;
                        }
                        let _e1506 = phi_1631_;
                        let _e1511 = max(min(_e1506, min(_e146.x, _e146.y)), 0f);
                        let _e1515 = ((abs(_e1054) - _e146) + vec2(_e1511));
                        phi_1644_ = false;
                        if ((_e143 & 32u) != 0u) {
                            phi_1644_ = (_e1511 > 0f);
                        }
                        let _e1518 = phi_1644_;
                        if _e1518 {
                            let _e1519 = max(_e1515, vec2<f32>(0f, 0f));
                            let _e1520 = (_e1519 * _e1519);
                            let _e1522 = sqrt(length(_e1520));
                            if (_e1522 > 0.0001f) {
                                phi_1660_ = (length((_e1520 * _e1519)) / ((_e1522 * _e1522) * _e1522));
                            } else {
                                phi_1660_ = 1f;
                            }
                            let _e1530 = phi_1660_;
                            phi_1677_ = (((min(max(_e1515.x, _e1515.y), 0f) + _e1522) - _e1511) / max(_e1530, 0.0001f));
                            break;
                        }
                        phi_1677_ = ((min(max(_e1515.x, _e1515.y), 0f) + length(max(_e1515, vec2<f32>(0f, 0f)))) - _e1511);
                        break;
                    }
                }
                let _e1548 = phi_1677_;
                let _e1550 = ((_e1054 + _e146) / _e145);
                if ((_e143 & 3u) == 3u) {
                    let _e1554 = invarTEXCOORD10_1[0i];
                    let _e1555 = (_e1554 & 65535u);
                    let _e1562 = ((_e1554 >> bitcast<u32>(20u)) & 3u);
                    if (_e1562 == 1u) {
                        let _e1568 = _e138.xy;
                        let _e1569 = length(_e1568);
                        if (_e1569 > 0.0001f) {
                            phi_1708_ = (_e1568 / vec2(_e1569));
                        } else {
                            phi_1708_ = vec2<f32>(0f, 1f);
                        }
                        let _e1574 = phi_1708_;
                        phi_1754_ = clamp((0.5f + (dot((_e1550 - vec2<f32>(0.5f, 0.5f)), _e1574) / (2f * max((0.5f * (abs(_e1574.x) + abs(_e1574.y))), 0.0001f)))), 0f, 1f);
                    } else {
                        if (_e1562 == 2u) {
                            phi_1753_ = clamp(length(((_e1550 - _e138.xy) * 2f)), 0f, 1f);
                        } else {
                            phi_1752_ = 0f;
                            if (_e1562 == 3u) {
                                let _e1596 = (_e1550 - _e138.xy);
                                let _e1600 = g_grad_stops.member[_e1555].p0_;
                                if ((abs(_e1596.x) + abs(_e1596.y)) > 0.000001f) {
                                    phi_1748_ = atan2(_e1596.y, _e1596.x);
                                } else {
                                    phi_1748_ = 0f;
                                }
                                let _e1609 = phi_1748_;
                                phi_1752_ = fract(((_e1609 - _e1600) * 0.15915494f));
                            }
                            let _e1614 = phi_1752_;
                            phi_1753_ = _e1614;
                        }
                        let _e1616 = phi_1753_;
                        phi_1754_ = _e1616;
                    }
                    let _e1618 = phi_1754_;
                    let _e1622 = g_grad_stops.member[_e1555].rgba8_;
                    let _e1626 = g_grad_stops.member[_e1555].pos;
                    phi_1760_ = 1u;
                    phi_1763_ = _e1626;
                    phi_1765_ = _e1622;
                    loop {
                        let _e1628 = phi_1760_;
                        let _e1630 = phi_1763_;
                        let _e1632 = phi_1765_;
                        phi_1776_ = _e1630;
                        phi_1777_ = _e1632;
                        local_15 = _e1632;
                        local_16 = _e1632;
                        local_17 = _e1632;
                        local_18 = _e1632;
                        local_19 = _e1630;
                        local_20 = _e1630;
                        local_21 = _e1630;
                        if (_e1628 < clamp(((_e1554 >> bitcast<u32>(16u)) & 15u), 2u, 8u)) {
                            let _e1634 = (_e1555 + _e1628);
                            let _e1638 = g_grad_stops.member[_e1634].rgba8_;
                            let _e1642 = g_grad_stops.member[_e1634].pos;
                            local_27 = _e1642;
                            local_28 = _e1638;
                            if (_e1618 < _e1642) {
                                phi_1776_ = _e1642;
                                phi_1777_ = _e1638;
                                break;
                            }
                            continue;
                        } else {
                            break;
                        }
                        continuing {
                            phi_1760_ = (_e1628 + 1u);
                            let _e2155 = local_27;
                            phi_1763_ = _e2155;
                            let _e2158 = local_28;
                            phi_1765_ = _e2158;
                        }
                    }
                    let _e1646 = phi_1776_;
                    let _e1648 = phi_1777_;
                    let _e1650 = local_15;
                    let _e1654 = local_16;
                    let _e1660 = local_17;
                    let _e1666 = local_18;
                    let _e1672 = (vec4<f32>(f32((_e1650 & 255u)), f32(((_e1654 >> bitcast<u32>(8u)) & 255u)), f32(((_e1660 >> bitcast<u32>(16u)) & 255u)), f32(((_e1666 >> bitcast<u32>(24u)) & 255u))) * 0.003921569f);
                    if (_e1672.x <= 0.04045f) {
                        phi_1801_ = (_e1672.x * 0.07739938f);
                    } else {
                        phi_1801_ = pow(max(((_e1672.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e1681 = phi_1801_;
                    if (_e1672.y <= 0.04045f) {
                        phi_1812_ = (_e1672.y * 0.07739938f);
                    } else {
                        phi_1812_ = pow(max(((_e1672.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e1690 = phi_1812_;
                    if (_e1672.z <= 0.04045f) {
                        phi_1823_ = (_e1672.z * 0.07739938f);
                    } else {
                        phi_1823_ = pow(max(((_e1672.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e1699 = phi_1823_;
                    let _e1701 = vec4<f32>(_e1681, _e1690, _e1699, _e1672.w);
                    let _e1717 = (vec4<f32>(f32((_e1648 & 255u)), f32(((_e1648 >> bitcast<u32>(8u)) & 255u)), f32(((_e1648 >> bitcast<u32>(16u)) & 255u)), f32(((_e1648 >> bitcast<u32>(24u)) & 255u))) * 0.003921569f);
                    if (_e1717.x <= 0.04045f) {
                        phi_1849_ = (_e1717.x * 0.07739938f);
                    } else {
                        phi_1849_ = pow(max(((_e1717.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e1726 = phi_1849_;
                    if (_e1717.y <= 0.04045f) {
                        phi_1860_ = (_e1717.y * 0.07739938f);
                    } else {
                        phi_1860_ = pow(max(((_e1717.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e1735 = phi_1860_;
                    if (_e1717.z <= 0.04045f) {
                        phi_1871_ = (_e1717.z * 0.07739938f);
                    } else {
                        phi_1871_ = pow(max(((_e1717.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e1744 = phi_1871_;
                    let _e1746 = vec4<f32>(_e1726, _e1735, _e1744, _e1717.w);
                    let _e1748 = local_19;
                    let _e1749 = (_e1646 - _e1748);
                    if (_e1749 > 0.000001f) {
                        let _e1752 = local_20;
                        phi_1884_ = clamp(((_e1618 - _e1752) / _e1749), 0f, 1f);
                    } else {
                        let _e1757 = local_21;
                        phi_1884_ = select(1f, 0f, (_e1618 < _e1757));
                    }
                    let _e1761 = phi_1884_;
                    if (((_e1554 >> bitcast<u32>(22u)) & 1u) != 0u) {
                        let _e1762 = _e1701.xyz;
                        let _e1768 = pow(max(vec3<f32>(dot(_e1762, vec3<f32>(0.41222146f, 0.53633255f, 0.051445995f)), dot(_e1762, vec3<f32>(0.2119035f, 0.6806995f, 0.10739696f)), dot(_e1762, vec3<f32>(0.08830246f, 0.28171885f, 0.6299787f))), vec3<f32>(0f, 0f, 0f)), vec3<f32>(0.33333334f, 0.33333334f, 0.33333334f));
                        let _e1773 = _e1746.xyz;
                        let _e1779 = pow(max(vec3<f32>(dot(_e1773, vec3<f32>(0.41222146f, 0.53633255f, 0.051445995f)), dot(_e1773, vec3<f32>(0.2119035f, 0.6806995f, 0.10739696f)), dot(_e1773, vec3<f32>(0.08830246f, 0.28171885f, 0.6299787f))), vec3<f32>(0f, 0f, 0f)), vec3<f32>(0.33333334f, 0.33333334f, 0.33333334f));
                        let _e1785 = mix(vec3<f32>(dot(_e1768, vec3<f32>(0.21045426f, 0.7936178f, -0.004072047f)), dot(_e1768, vec3<f32>(1.9779985f, -2.4285922f, 0.4505937f)), dot(_e1768, vec3<f32>(0.025904037f, 0.78277177f, -0.80867577f))), vec3<f32>(dot(_e1779, vec3<f32>(0.21045426f, 0.7936178f, -0.004072047f)), dot(_e1779, vec3<f32>(1.9779985f, -2.4285922f, 0.4505937f)), dot(_e1779, vec3<f32>(0.025904037f, 0.78277177f, -0.80867577f))), vec3(_e1761));
                        let _e1801 = vec3<f32>(((_e1785.x + (0.39633778f * _e1785.y)) + (0.21580376f * _e1785.z)), ((_e1785.x - (0.105561346f * _e1785.y)) - (0.06385417f * _e1785.z)), ((_e1785.x - (0.08948418f * _e1785.y)) - (1.2914855f * _e1785.z)));
                        let _e1803 = ((_e1801 * _e1801) * _e1801);
                        let _e1808 = clamp(vec3<f32>(dot(_e1803, vec3<f32>(4.0767417f, -3.3077116f, 0.23096994f)), dot(_e1803, vec3<f32>(-1.268438f, 2.6097574f, -0.34131938f)), dot(_e1803, vec3<f32>(-0.0041960864f, -0.7034186f, 1.7076147f))), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                        phi_1942_ = vec4<f32>(_e1808.x, _e1808.y, _e1808.z, mix(_e1672.w, _e1717.w, _e1761));
                    } else {
                        phi_1942_ = mix(_e1701, _e1746, vec4(_e1761));
                    }
                    let _e1817 = phi_1942_;
                    phi_1985_ = _e1817;
                    phi_1986_ = true;
                } else {
                    if ((_e143 & 1u) != 0u) {
                        let _e1820 = _e138.xy;
                        let _e1821 = length(_e1820);
                        if (_e1821 > 0.0001f) {
                            phi_1956_ = (_e1820 / vec2(_e1821));
                        } else {
                            phi_1956_ = vec2<f32>(0f, 1f);
                        }
                        let _e1826 = phi_1956_;
                        phi_1983_ = mix(_e135, _e136, vec4(clamp((0.5f + (dot((_e1550 - vec2<f32>(0.5f, 0.5f)), _e1826) / (2f * max((0.5f * (abs(_e1826.x) + abs(_e1826.y))), 0.0001f)))), 0f, 1f)));
                        phi_1984_ = true;
                    } else {
                        let _e1843 = ((_e143 & 2u) != 0u);
                        phi_1982_ = _e135;
                        if _e1843 {
                            phi_1982_ = mix(_e135, _e136, vec4(clamp(length(((_e1550 - vec2<f32>(0.5f, 0.5f)) * 2f)), 0f, 1f)));
                        }
                        let _e1851 = phi_1982_;
                        phi_1983_ = _e1851;
                        phi_1984_ = _e1843;
                    }
                    let _e1853 = phi_1983_;
                    let _e1855 = phi_1984_;
                    phi_1985_ = _e1853;
                    phi_1986_ = _e1855;
                }
                let _e1857 = phi_1985_;
                let _e1859 = phi_1986_;
                phi_2069_ = _e1857;
                if _e1859 {
                    let _e1864 = clamp(_e1857, vec4<f32>(0f, 0f, 0f, 0f), vec4<f32>(1f, 1f, 1f, 1f));
                    if (_e1864.x <= 0.0031308f) {
                        phi_2004_ = (_e1864.x * 12.92f);
                    } else {
                        phi_2004_ = ((1.055f * pow(max(_e1864.x, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e1873 = phi_2004_;
                    if (_e1864.y <= 0.0031308f) {
                        phi_2015_ = (_e1864.y * 12.92f);
                    } else {
                        phi_2015_ = ((1.055f * pow(max(_e1864.y, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e1882 = phi_2015_;
                    if (_e1864.z <= 0.0031308f) {
                        phi_2026_ = (_e1864.z * 12.92f);
                    } else {
                        phi_2026_ = ((1.055f * pow(max(_e1864.z, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e1891 = phi_2026_;
                    let _e1898 = clamp((vec4<f32>(_e1873, _e1882, _e1891, f32()).xyz + vec3(((fract((52.982918f * fract(dot(_e131, vec2<f32>(0.06711056f, 0.00583715f))))) - 0.5f) * 0.003921569f))), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                    if (_e1898.x <= 0.04045f) {
                        phi_2044_ = (_e1898.x * 0.07739938f);
                    } else {
                        phi_2044_ = pow(max(((_e1898.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e1907 = phi_2044_;
                    if (_e1898.y <= 0.04045f) {
                        phi_2055_ = (_e1898.y * 0.07739938f);
                    } else {
                        phi_2055_ = pow(max(((_e1898.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e1916 = phi_2055_;
                    if (_e1898.z <= 0.04045f) {
                        phi_2066_ = (_e1898.z * 0.07739938f);
                    } else {
                        phi_2066_ = pow(max(((_e1898.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e1925 = phi_2066_;
                    phi_2069_ = vec4<f32>(_e1907, _e1916, _e1925, _e1857.w);
                }
                let _e1929 = phi_2069_;
                let _e1931 = invarTEXCOORD7_1[2i];
                let _e1933 = invarTEXCOORD7_1[3i];
                let _e1935 = (1f / max(_e1933, 0.5f));
                let _e1938 = clamp((0.5f - (_e1548 * _e1935)), 0f, 1f);
                if (_e1931 > 0f) {
                    phi_2087_ = clamp((0.5f - ((_e1548 + _e1931) * _e1935)), 0f, 1f);
                } else {
                    phi_2087_ = _e1938;
                }
                let _e1945 = phi_2087_;
                let _e1947 = max((_e1938 - _e1945), 0f);
                let _e1953 = invarTEXCOORD6_1[3i];
                phi_2109_ = ((vec4<f32>(_e137.x, _e137.y, _e137.z, 1f) * (_e1953 * _e1947)) + ((vec4<f32>(_e1929.x, _e1929.y, _e1929.z, 1f) * _e1929.w) * (_e1945 + (_e1947 * (1f - _e1953)))));
            }
            let _e1968 = phi_2109_;
            let _e1969 = (_e1968 * _e1039);
            phi_2117_ = false;
            if ((_e143 & 2147483648u) != 0u) {
                phi_2117_ = (_e1969.w > 0.00001f);
            }
            let _e1975 = phi_2117_;
            phi_2161_ = _e1969;
            if _e1975 {
                let _e1980 = clamp((_e1969.xyz / vec3(_e1969.w)), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                if (_e1980.x <= 0.0031308f) {
                    phi_2135_ = (_e1980.x * 12.92f);
                } else {
                    phi_2135_ = ((1.055f * pow(max(_e1980.x, 0f), 0.41666666f)) - 0.055f);
                }
                let _e1989 = phi_2135_;
                if (_e1980.y <= 0.0031308f) {
                    phi_2146_ = (_e1980.y * 12.92f);
                } else {
                    phi_2146_ = ((1.055f * pow(max(_e1980.y, 0f), 0.41666666f)) - 0.055f);
                }
                let _e1998 = phi_2146_;
                if (_e1980.z <= 0.0031308f) {
                    phi_2157_ = (_e1980.z * 12.92f);
                } else {
                    phi_2157_ = ((1.055f * pow(max(_e1980.z, 0f), 0.41666666f)) - 0.055f);
                }
                let _e2007 = phi_2157_;
                let _e2009 = (vec3<f32>(_e1989, _e1998, _e2007) * _e1969.w);
                phi_2161_ = vec4<f32>(_e2009.x, _e2009.y, _e2009.z, _e1969.w);
            }
            let _e2016 = phi_2161_;
            phi_2162_ = _e2016;
            break;
        }
    }
    let _e2018 = phi_2162_;
    outvarSV_Target0_ = _e2018;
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
