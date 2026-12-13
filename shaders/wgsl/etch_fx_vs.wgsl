// HLSL source SHA-256 b84de32e75ed3a4c57d304f046e5acd89dda533ed8d1272c1a049b7319bbbed0
struct Prim {
    bounds: vec4<f32>,
    clip: vec4<f32>,
    payload: vec4<u32>,
    style: vec4<u32>,
}

struct type_u002e_StructuredBuffer_u002e_Prim {
    member: array<Prim>,
}

struct type_u002e_StructuredBuffer_u002e_uint {
    member: array<u32>,
}

struct type_u002e_GlobalsVS {
    g_viewport_size: vec2<f32>,
    g_inv_viewport_size: vec2<f32>,
    g_dpi_scale: f32,
    g_time_seconds: f32,
    g_frame_index: u32,
    g_flags: u32,
}

struct VertexOutput {
    @builtin(position) member: vec4<f32>,
    @location(0) member_1: vec2<f32>,
    @location(1) @interpolate(flat) member_2: vec4<f32>,
    @location(2) @interpolate(flat) member_3: vec4<f32>,
    @location(3) @interpolate(flat) member_4: vec4<f32>,
    @location(4) @interpolate(flat) member_5: vec4<f32>,
    @location(5) @interpolate(flat) member_6: vec4<f32>,
    @location(6) @interpolate(flat) member_7: vec4<f32>,
    @location(7) @interpolate(flat) member_8: vec4<f32>,
    @location(8) @interpolate(flat) member_9: vec4<f32>,
    @location(9) @interpolate(flat) member_10: vec4<u32>,
}

@group(0) @binding(0)
var<storage> g_prims: type_u002e_StructuredBuffer_u002e_Prim;
@group(0) @binding(1)
var<storage> g_prim_depths: type_u002e_StructuredBuffer_u002e_uint;
@group(1) @binding(0)
var<uniform> GlobalsVS: type_u002e_GlobalsVS;
var<private> global: u32;
var<private> global_1: u32;
var<private> global_2: vec4<f32> = vec4<f32>(0f, 0f, 0f, 1f);
var<private> out_u002e_var_u002e_TEXCOORD0_: vec2<f32>;
var<private> out_u002e_var_u002e_TEXCOORD1_: vec4<f32>;
var<private> out_u002e_var_u002e_TEXCOORD2_: vec4<f32>;
var<private> out_u002e_var_u002e_TEXCOORD3_: vec4<f32>;
var<private> out_u002e_var_u002e_TEXCOORD4_: vec4<f32>;
var<private> out_u002e_var_u002e_TEXCOORD5_: vec4<f32>;
var<private> out_u002e_var_u002e_TEXCOORD6_: vec4<f32>;
var<private> out_u002e_var_u002e_TEXCOORD7_: vec4<f32>;
var<private> out_u002e_var_u002e_TEXCOORD8_: vec4<f32>;
var<private> out_u002e_var_u002e_TEXCOORD9_: vec4<u32>;

fn vs_main_1() {
    var kCorners: array<vec2<f32>, 6>;
    var phi_137_: f32;
    var phi_146_: u32;
    var phi_267_: f32;
    var phi_268_: f32;
    var phi_367_: vec4<f32>;
    var phi_368_: vec4<f32>;
    var phi_393_: f32;
    var phi_404_: f32;
    var phi_415_: f32;
    var phi_442_: f32;
    var phi_453_: f32;
    var phi_464_: f32;
    var phi_468_: vec4<f32>;
    var phi_469_: vec4<f32>;
    var phi_470_: vec4<f32>;
    var phi_498_: f32;
    var phi_509_: f32;
    var phi_520_: f32;
    var phi_523_: vec4<f32>;
    var phi_524_: vec4<f32>;
    var phi_525_: vec4<f32>;
    var phi_573_: f32;
    var phi_584_: f32;
    var phi_595_: f32;
    var phi_598_: vec4<f32>;
    var phi_599_: vec4<f32>;
    var phi_600_: vec4<f32>;
    var phi_601_: vec2<f32>;
    var phi_610_: vec4<f32>;
    var phi_611_: vec4<f32>;
    var phi_612_: vec4<f32>;
    var phi_613_: vec2<f32>;
    var phi_614_: vec2<f32>;
    var phi_626_: f32;
    var phi_669_: f32;
    var phi_680_: f32;
    var phi_691_: f32;
    var phi_718_: f32;
    var phi_729_: f32;
    var phi_740_: f32;

    let _e71 = global;
    let _e72 = global_1;
    let _e74 = GlobalsVS.g_flags;
    let _e76 = ((_e74 & 16777215u) + _e72);
    let _e80 = g_prims.member[_e76].bounds;
    let _e82 = g_prims.member[_e76].clip;
    let _e84 = g_prims.member[_e76].payload;
    let _e86 = g_prims.member[_e76].style;
    let _e88 = (_e86.x & 15u);
    let _e93 = ((_e86.x & 262144u) != 0u);
    if _e93 {
        phi_137_ = 0f;
    } else {
        phi_137_ = (f32(((_e86.x >> u32(20u)) & 4095u)) * select(0.25f, -0.25f, ((_e86.x & 524288u) != 0u)));
    }
    let _e103 = phi_137_;
    if _e93 {
        phi_146_ = ((_e86.x >> u32(20u)) | (((_e86.x >> u32(14u)) & 15u) << u32(12u)));
    } else {
        phi_146_ = 0u;
    }
    let _e113 = phi_146_;
    let _e130 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e86.w & 65535u)).x), ((((_e86.w & 32768u) << u32(16u)) | 2139095040u) | ((_e86.w & 1023u) << u32(13u))), ((_e86.w & 32767u) > 31744u)));
    let _e132 = (_e86.w >> u32(16u));
    let _e148 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e132 & 65535u)).x), ((((_e132 & 32768u) << u32(16u)) | 2139095040u) | ((_e132 & 1023u) << u32(13u))), ((_e132 & 32767u) > 31744u)));
    let _e150 = (_e84.z & 65535u);
    let _e165 = bitcast<f32>(select(bitcast<u32>(unpack2x16float(_e150).x), ((((_e84.z & 32768u) << u32(16u)) | 2139095040u) | ((_e84.z & 1023u) << u32(13u))), ((_e84.z & 32767u) > 31744u)));
    let _e167 = (_e84.z >> u32(16u));
    let _e168 = (_e167 & 65535u);
    let _e183 = bitcast<f32>(select(bitcast<u32>(unpack2x16float(_e168).x), ((((_e167 & 32768u) << u32(16u)) | 2139095040u) | ((_e167 & 1023u) << u32(13u))), ((_e167 & 32767u) > 31744u)));
    let _e184 = vec2<f32>(_e165, _e183);
    let _e201 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e84.w & 65535u)).x), ((((_e84.w & 32768u) << u32(16u)) | 2139095040u) | ((_e84.w & 1023u) << u32(13u))), ((_e84.w & 32767u) > 31744u)));
    let _e203 = (_e84.w >> u32(16u));
    let _e219 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e203 & 65535u)).x), ((((_e203 & 32768u) << u32(16u)) | 2139095040u) | ((_e203 & 1023u) << u32(13u))), ((_e203 & 32767u) > 31744u)));
    let _e220 = vec2<f32>(_e201, _e219);
    let _e221 = (_e88 == 11u);
    if _e221 {
        phi_268_ = 1f;
    } else {
        phi_267_ = 0f;
        if (_e88 == 12u) {
            let _e225 = (_e84.y >> u32(16u));
            phi_267_ = max((max(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e225 & 65535u)).x), ((((_e225 & 32768u) << u32(16u)) | 2139095040u) | ((_e225 & 1023u) << u32(13u))), ((_e225 & 32767u) > 31744u))), 1f) + 2f), ((_e148 * 0.5f) + 1f));
        }
        let _e248 = phi_267_;
        phi_268_ = _e248;
    }
    let _e250 = phi_268_;
    kCorners = array<vec2<f32>, 6>(vec2<f32>(0f, 0f), vec2<f32>(1f, 0f), vec2<f32>(1f, 1f), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f), vec2<f32>(0f, 1f));
    let _e253 = kCorners[(_e71 % 6u)];
    let _e254 = _e80.xy;
    let _e255 = vec2(_e250);
    let _e259 = max((_e254 - _e255), (_e82.xy - vec2<f32>(1f, 1f)));
    let _e267 = mix(_e259, max(min(((_e254 + _e80.zw) + _e255), (_e82.zw + vec2<f32>(1f, 1f))), _e259), _e253);
    let _e268 = vec4<f32>(0f, 1f, _e130, _e148);
    if (_e88 == 6u) {
        phi_610_ = _e268;
        phi_611_ = vec4<f32>(bitcast<f32>(_e84.x), bitcast<f32>(_e84.y), _e165, _e183);
        phi_612_ = vec4<f32>(_e201, _e219, 0f, 0f);
        phi_613_ = _e220;
        phi_614_ = _e184;
    } else {
        let _e270 = (_e88 == 7u);
        if _e270 {
            let _e510 = (vec2<f32>(f32((_e84.x & 65535u)), f32(((_e84.x >> u32(16u)) & 65535u))) * 0.000015259022f);
            let _e519 = (vec2<f32>(f32((_e84.y & 65535u)), f32(((_e84.y >> u32(16u)) & 65535u))) * 0.000015259022f);
            let _e542 = (vec4<f32>(f32((_e84.w & 255u)), f32(((_e84.w >> u32(8u)) & 255u)), f32((_e203 & 255u)), f32(((_e84.w >> u32(24u)) & 255u))) * 0.003921569f);
            if (_e542.x <= 0.04045f) {
                phi_573_ = (_e542.x * 0.07739938f);
            } else {
                phi_573_ = pow(max(((_e542.x + 0.055f) * 0.94786733f), 0f), 2.4f);
            }
            let _e551 = phi_573_;
            if (_e542.y <= 0.04045f) {
                phi_584_ = (_e542.y * 0.07739938f);
            } else {
                phi_584_ = pow(max(((_e542.y + 0.055f) * 0.94786733f), 0f), 2.4f);
            }
            let _e560 = phi_584_;
            if (_e542.z <= 0.04045f) {
                phi_595_ = (_e542.z * 0.07739938f);
            } else {
                phi_595_ = pow(max(((_e542.z + 0.055f) * 0.94786733f), 0f), 2.4f);
            }
            let _e569 = phi_595_;
            phi_598_ = _e268;
            phi_599_ = vec4<f32>(_e510.x, _e510.y, _e519.x, _e519.y);
            phi_600_ = vec4<f32>(_e551, _e560, _e569, _e542.w);
            phi_601_ = (vec2<f32>(f32(_e150), f32(_e168)) * 0.000015259022f);
        } else {
            if (_e88 == 8u) {
                let _e466 = (vec4<f32>(f32((_e84.w & 255u)), f32(((_e84.w >> u32(8u)) & 255u)), f32((_e203 & 255u)), f32(((_e84.w >> u32(24u)) & 255u))) * 0.003921569f);
                if (_e466.x <= 0.04045f) {
                    phi_498_ = (_e466.x * 0.07739938f);
                } else {
                    phi_498_ = pow(max(((_e466.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                }
                let _e475 = phi_498_;
                if (_e466.y <= 0.04045f) {
                    phi_509_ = (_e466.y * 0.07739938f);
                } else {
                    phi_509_ = pow(max(((_e466.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                }
                let _e484 = phi_509_;
                if (_e466.z <= 0.04045f) {
                    phi_520_ = (_e466.z * 0.07739938f);
                } else {
                    phi_520_ = pow(max(((_e466.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                }
                let _e493 = phi_520_;
                phi_523_ = _e268;
                phi_524_ = vec4<f32>(bitcast<f32>(_e84.x), bitcast<f32>(_e84.y), _e165, _e183);
                phi_525_ = vec4<f32>(_e475, _e484, _e493, _e466.w);
            } else {
                if _e221 {
                    let _e365 = (vec4<f32>(f32((_e84.x & 255u)), f32(((_e84.x >> u32(8u)) & 255u)), f32(((_e84.x >> u32(16u)) & 255u)), f32(((_e84.x >> u32(24u)) & 255u))) * 0.003921569f);
                    if (_e365.x <= 0.04045f) {
                        phi_393_ = (_e365.x * 0.07739938f);
                    } else {
                        phi_393_ = pow(max(((_e365.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e374 = phi_393_;
                    if (_e365.y <= 0.04045f) {
                        phi_404_ = (_e365.y * 0.07739938f);
                    } else {
                        phi_404_ = pow(max(((_e365.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e383 = phi_404_;
                    if (_e365.z <= 0.04045f) {
                        phi_415_ = (_e365.z * 0.07739938f);
                    } else {
                        phi_415_ = pow(max(((_e365.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e392 = phi_415_;
                    let _e411 = (vec4<f32>(f32((_e84.y & 255u)), f32(((_e84.y >> u32(8u)) & 255u)), f32(((_e84.y >> u32(16u)) & 255u)), f32(((_e84.y >> u32(24u)) & 255u))) * 0.003921569f);
                    if (_e411.x <= 0.04045f) {
                        phi_442_ = (_e411.x * 0.07739938f);
                    } else {
                        phi_442_ = pow(max(((_e411.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e420 = phi_442_;
                    if (_e411.y <= 0.04045f) {
                        phi_453_ = (_e411.y * 0.07739938f);
                    } else {
                        phi_453_ = pow(max(((_e411.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e429 = phi_453_;
                    if (_e411.z <= 0.04045f) {
                        phi_464_ = (_e411.z * 0.07739938f);
                    } else {
                        phi_464_ = pow(max(((_e411.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e438 = phi_464_;
                    phi_468_ = vec4<f32>(_e130, _e148, 0f, 0f);
                    phi_469_ = vec4<f32>(_e420, _e429, _e438, _e411.w);
                    phi_470_ = vec4<f32>(_e374, _e383, _e392, _e365.w);
                } else {
                    phi_367_ = _e268;
                    phi_368_ = vec4<f32>(0f, 0f, 1f, 1f);
                    if (_e88 == 12u) {
                        let _e291 = (_e84.x >> u32(16u));
                        let _e326 = (_e84.y >> u32(16u));
                        phi_367_ = vec4<f32>(_e130, _e148, 0f, 0f);
                        phi_368_ = vec4<f32>(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e84.x & 65535u)).x), ((((_e84.x & 32768u) << u32(16u)) | 2139095040u) | ((_e84.x & 1023u) << u32(13u))), ((_e84.x & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e291 & 65535u)).x), ((((_e291 & 32768u) << u32(16u)) | 2139095040u) | ((_e291 & 1023u) << u32(13u))), ((_e291 & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e84.y & 65535u)).x), ((((_e84.y & 32768u) << u32(16u)) | 2139095040u) | ((_e84.y & 1023u) << u32(13u))), ((_e84.y & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e326 & 65535u)).x), ((((_e326 & 32768u) << u32(16u)) | 2139095040u) | ((_e326 & 1023u) << u32(13u))), ((_e326 & 32767u) > 31744u))));
                    }
                    let _e346 = phi_367_;
                    let _e348 = phi_368_;
                    phi_468_ = _e346;
                    phi_469_ = _e348;
                    phi_470_ = vec4<f32>(0f, 0f, 0f, 0f);
                }
                let _e443 = phi_468_;
                let _e445 = phi_469_;
                let _e447 = phi_470_;
                phi_523_ = _e443;
                phi_524_ = _e445;
                phi_525_ = _e447;
            }
            let _e497 = phi_523_;
            let _e499 = phi_524_;
            let _e501 = phi_525_;
            phi_598_ = _e497;
            phi_599_ = _e499;
            phi_600_ = _e501;
            phi_601_ = _e184;
        }
        let _e573 = phi_598_;
        let _e575 = phi_599_;
        let _e577 = phi_600_;
        let _e579 = phi_601_;
        phi_610_ = _e573;
        phi_611_ = _e575;
        phi_612_ = _e577;
        phi_613_ = select(_e220, vec2<f32>(0f, 0f), vec2(_e270));
        phi_614_ = _e579;
    }
    let _e589 = phi_610_;
    let _e591 = phi_611_;
    let _e593 = phi_612_;
    let _e595 = phi_613_;
    let _e597 = phi_614_;
    if ((_e74 & 1073741824u) != 0u) {
        let _e602 = g_prim_depths.member[_e76];
        phi_626_ = (1f - (f32((_e602 + 1u)) * 0.00000011920929f));
    } else {
        phi_626_ = 0f;
    }
    let _e608 = phi_626_;
    let _e612 = GlobalsVS.g_inv_viewport_size[0i];
    let _e619 = GlobalsVS.g_inv_viewport_size[1i];
    let _e645 = (vec4<f32>(f32((_e86.y & 255u)), f32(((_e86.y >> u32(8u)) & 255u)), f32(((_e86.y >> u32(16u)) & 255u)), f32(((_e86.y >> u32(24u)) & 255u))) * 0.003921569f);
    if (_e645.x <= 0.04045f) {
        phi_669_ = (_e645.x * 0.07739938f);
    } else {
        phi_669_ = pow(max(((_e645.x + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e654 = phi_669_;
    if (_e645.y <= 0.04045f) {
        phi_680_ = (_e645.y * 0.07739938f);
    } else {
        phi_680_ = pow(max(((_e645.y + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e663 = phi_680_;
    if (_e645.z <= 0.04045f) {
        phi_691_ = (_e645.z * 0.07739938f);
    } else {
        phi_691_ = pow(max(((_e645.z + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e672 = phi_691_;
    let _e691 = (vec4<f32>(f32((_e86.z & 255u)), f32(((_e86.z >> u32(8u)) & 255u)), f32(((_e86.z >> u32(16u)) & 255u)), f32(((_e86.z >> u32(24u)) & 255u))) * 0.003921569f);
    if (_e691.x <= 0.04045f) {
        phi_718_ = (_e691.x * 0.07739938f);
    } else {
        phi_718_ = pow(max(((_e691.x + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e700 = phi_718_;
    if (_e691.y <= 0.04045f) {
        phi_729_ = (_e691.y * 0.07739938f);
    } else {
        phi_729_ = pow(max(((_e691.y + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e709 = phi_729_;
    if (_e691.z <= 0.04045f) {
        phi_740_ = (_e691.z * 0.07739938f);
    } else {
        phi_740_ = pow(max(((_e691.z + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e718 = phi_740_;
    global_2 = vec4<f32>((((_e267.x * _e612) * 2f) - 1f), (1f - ((_e267.y * _e619) * 2f)), _e608, 1f);
    out_u002e_var_u002e_TEXCOORD0_ = _e267;
    out_u002e_var_u002e_TEXCOORD1_ = _e80;
    out_u002e_var_u002e_TEXCOORD2_ = _e82;
    out_u002e_var_u002e_TEXCOORD3_ = vec4<f32>(_e597.x, _e597.y, _e595.x, _e595.y);
    out_u002e_var_u002e_TEXCOORD4_ = vec4<f32>(_e654, _e663, _e672, _e645.w);
    out_u002e_var_u002e_TEXCOORD5_ = _e593;
    out_u002e_var_u002e_TEXCOORD6_ = vec4<f32>(_e700, _e709, _e718, _e691.w);
    out_u002e_var_u002e_TEXCOORD7_ = _e591;
    out_u002e_var_u002e_TEXCOORD8_ = _e589;
    out_u002e_var_u002e_TEXCOORD9_ = vec4<u32>(_e88, (((_e86.x >> u32(4u)) & 63u) | (_e74 & 2147483648u)), _e113, bitcast<u32>(_e103));
    return;
}

@vertex
fn vs_main(@builtin(vertex_index) param: u32, @builtin(instance_index) param_1: u32) -> VertexOutput {
    global = param;
    global_1 = param_1;
    vs_main_1();
    let _e15 = global_2;
    let _e16 = out_u002e_var_u002e_TEXCOORD0_;
    let _e17 = out_u002e_var_u002e_TEXCOORD1_;
    let _e18 = out_u002e_var_u002e_TEXCOORD2_;
    let _e19 = out_u002e_var_u002e_TEXCOORD3_;
    let _e20 = out_u002e_var_u002e_TEXCOORD4_;
    let _e21 = out_u002e_var_u002e_TEXCOORD5_;
    let _e22 = out_u002e_var_u002e_TEXCOORD6_;
    let _e23 = out_u002e_var_u002e_TEXCOORD7_;
    let _e24 = out_u002e_var_u002e_TEXCOORD8_;
    let _e25 = out_u002e_var_u002e_TEXCOORD9_;
    return VertexOutput(_e15, _e16, _e17, _e18, _e19, _e20, _e21, _e22, _e23, _e24, _e25);
}
