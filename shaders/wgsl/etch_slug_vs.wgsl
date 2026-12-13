// HLSL source SHA-256 9ea5c22aa81f7c2a1b98437772fc2c27e863bfb352afd46d16037349bad2fb72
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
    @location(6) @interpolate(flat) member_7: vec4<u32>,
    @location(7) @interpolate(flat) member_8: vec2<f32>,
    @location(8) @interpolate(flat) member_9: vec2<u32>,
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
var<private> out_u002e_var_u002e_TEXCOORD6_: vec4<u32>;
var<private> out_u002e_var_u002e_TEXCOORD7_: vec2<f32>;
var<private> out_u002e_var_u002e_TEXCOORD8_: vec2<u32>;

fn vs_main_1() {
    var kCorners: array<vec2<f32>, 6>;
    var phi_135_: f32;
    var phi_144_: u32;
    var phi_159_: f32;
    var phi_181_: vec2<f32>;
    var phi_182_: vec2<f32>;
    var phi_222_: f32;
    var phi_233_: f32;
    var phi_244_: f32;
    var phi_278_: vec4<f32>;
    var phi_279_: vec4<f32>;
    var phi_313_: f32;
    var phi_324_: f32;
    var phi_335_: f32;
    var phi_369_: vec4<f32>;
    var phi_370_: vec4<f32>;
    var phi_376_: vec4<f32>;
    var phi_377_: vec4<f32>;
    var phi_378_: vec4<f32>;
    var phi_379_: vec4<f32>;
    var phi_391_: f32;
    var phi_429_: f32;
    var phi_440_: f32;
    var phi_451_: f32;

    let _e68 = global;
    let _e69 = global_1;
    let _e71 = GlobalsVS.g_flags;
    let _e73 = ((_e71 & 16777215u) + _e69);
    let _e77 = g_prims.member[_e73].bounds;
    let _e79 = g_prims.member[_e73].clip;
    let _e81 = g_prims.member[_e73].payload;
    let _e83 = g_prims.member[_e73].style;
    let _e85 = (_e83.x & 15u);
    let _e87 = (_e83.x >> u32(4u));
    let _e90 = ((_e83.x & 262144u) != 0u);
    if _e90 {
        phi_135_ = 0f;
    } else {
        phi_135_ = (f32(((_e83.x >> u32(20u)) & 4095u)) * select(0.25f, -0.25f, ((_e83.x & 524288u) != 0u)));
    }
    let _e100 = phi_135_;
    if _e90 {
        phi_144_ = ((_e83.x >> u32(20u)) | (((_e83.x >> u32(14u)) & 15u) << u32(12u)));
    } else {
        phi_144_ = 0u;
    }
    let _e110 = phi_144_;
    kCorners = array<vec2<f32>, 6>(vec2<f32>(0f, 0f), vec2<f32>(1f, 0f), vec2<f32>(1f, 1f), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f), vec2<f32>(0f, 1f));
    let _e113 = kCorners[(_e68 % 6u)];
    let _e114 = _e77.xy;
    let _e116 = _e77.zw;
    let _e119 = (_e85 == 4u);
    if _e119 {
        phi_159_ = bitcast<f32>(_e81.z);
    } else {
        phi_159_ = 0f;
    }
    let _e123 = phi_159_;
    let _e124 = cos(_e123);
    let _e125 = sin(_e123);
    phi_181_ = ((_e114 + _e116) + vec2<f32>(1f, 1f));
    phi_182_ = (_e114 - vec2<f32>(1f, 1f));
    if (_e123 != 0f) {
        let _e127 = (_e116 * 0.5f);
        let _e128 = abs(_e124);
        let _e131 = abs(_e125);
        let _e139 = (vec2<f32>(((_e128 * _e127.x) + (_e131 * _e127.y)), ((_e131 * _e127.x) + (_e128 * _e127.y))) + vec2<f32>(1f, 1f));
        let _e140 = (_e114 + _e127);
        phi_181_ = (_e140 + _e139);
        phi_182_ = (_e140 - _e139);
    }
    let _e144 = phi_181_;
    let _e146 = phi_182_;
    let _e149 = max(_e146, (_e79.xy - vec2<f32>(1f, 1f)));
    let _e154 = mix(_e149, max(min(_e144, (_e79.zw + vec2<f32>(1f, 1f))), _e149), _e113);
    if _e119 {
        if ((_e87 & 32u) != 0u) {
            phi_376_ = vec4<f32>(bitcast<f32>(_e83.z), bitcast<f32>(_e83.w), 0f, 0f);
            phi_377_ = vec4<f32>(0f, 0f, 0f, 0f);
        } else {
            phi_369_ = vec4<f32>(0f, 1f, 0f, 0f);
            phi_370_ = vec4<f32>(0f, 0f, 0f, 0f);
            if ((_e87 & 1u) != 0u) {
                let _e263 = (vec4<f32>(f32((_e83.z & 255u)), f32(((_e83.z >> u32(8u)) & 255u)), f32(((_e83.z >> u32(16u)) & 255u)), f32(((_e83.z >> u32(24u)) & 255u))) * 0.003921569f);
                if (_e263.x <= 0.04045f) {
                    phi_313_ = (_e263.x * 0.07739938f);
                } else {
                    phi_313_ = pow(max(((_e263.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                }
                let _e272 = phi_313_;
                if (_e263.y <= 0.04045f) {
                    phi_324_ = (_e263.y * 0.07739938f);
                } else {
                    phi_324_ = pow(max(((_e263.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                }
                let _e281 = phi_324_;
                if (_e263.z <= 0.04045f) {
                    phi_335_ = (_e263.z * 0.07739938f);
                } else {
                    phi_335_ = pow(max(((_e263.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                }
                let _e290 = phi_335_;
                let _e311 = (_e81.w >> u32(16u));
                phi_369_ = vec4<f32>(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e81.w & 65535u)).x), ((((_e81.w & 32768u) << u32(16u)) | 2139095040u) | ((_e81.w & 1023u) << u32(13u))), ((_e81.w & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e311 & 65535u)).x), ((((_e311 & 32768u) << u32(16u)) | 2139095040u) | ((_e311 & 1023u) << u32(13u))), ((_e311 & 32767u) > 31744u))), 0f, 0f);
                phi_370_ = vec4<f32>(_e272, _e281, _e290, _e263.w);
            }
            let _e330 = phi_369_;
            let _e332 = phi_370_;
            phi_376_ = _e330;
            phi_377_ = _e332;
        }
        let _e339 = phi_376_;
        let _e341 = phi_377_;
        phi_378_ = _e339;
        phi_379_ = _e341;
    } else {
        phi_278_ = vec4<f32>(0f, 1f, 0f, 0f);
        phi_279_ = vec4<f32>(0f, 0f, 0f, 0f);
        if ((_e87 & 3u) != 0u) {
            let _e173 = (vec4<f32>(f32((_e81.z & 255u)), f32(((_e81.z >> u32(8u)) & 255u)), f32(((_e81.z >> u32(16u)) & 255u)), f32(((_e81.z >> u32(24u)) & 255u))) * 0.003921569f);
            if (_e173.x <= 0.04045f) {
                phi_222_ = (_e173.x * 0.07739938f);
            } else {
                phi_222_ = pow(max(((_e173.x + 0.055f) * 0.94786733f), 0f), 2.4f);
            }
            let _e182 = phi_222_;
            if (_e173.y <= 0.04045f) {
                phi_233_ = (_e173.y * 0.07739938f);
            } else {
                phi_233_ = pow(max(((_e173.y + 0.055f) * 0.94786733f), 0f), 2.4f);
            }
            let _e191 = phi_233_;
            if (_e173.z <= 0.04045f) {
                phi_244_ = (_e173.z * 0.07739938f);
            } else {
                phi_244_ = pow(max(((_e173.z + 0.055f) * 0.94786733f), 0f), 2.4f);
            }
            let _e200 = phi_244_;
            let _e221 = (_e81.w >> u32(16u));
            phi_278_ = vec4<f32>(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e81.w & 65535u)).x), ((((_e81.w & 32768u) << u32(16u)) | 2139095040u) | ((_e81.w & 1023u) << u32(13u))), ((_e81.w & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e221 & 65535u)).x), ((((_e221 & 32768u) << u32(16u)) | 2139095040u) | ((_e221 & 1023u) << u32(13u))), ((_e221 & 32767u) > 31744u))), 0f, 0f);
            phi_279_ = vec4<f32>(_e182, _e191, _e200, _e173.w);
        }
        let _e240 = phi_278_;
        let _e242 = phi_279_;
        phi_378_ = _e240;
        phi_379_ = _e242;
    }
    let _e343 = phi_378_;
    let _e345 = phi_379_;
    if ((_e71 & 1073741824u) != 0u) {
        let _e350 = g_prim_depths.member[_e73];
        phi_391_ = (1f - (f32((_e350 + 1u)) * 0.00000011920929f));
    } else {
        phi_391_ = 0f;
    }
    let _e356 = phi_391_;
    let _e360 = GlobalsVS.g_inv_viewport_size[0i];
    let _e367 = GlobalsVS.g_inv_viewport_size[1i];
    let _e388 = (vec4<f32>(f32((_e83.y & 255u)), f32(((_e83.y >> u32(8u)) & 255u)), f32(((_e83.y >> u32(16u)) & 255u)), f32(((_e83.y >> u32(24u)) & 255u))) * 0.003921569f);
    if (_e388.x <= 0.04045f) {
        phi_429_ = (_e388.x * 0.07739938f);
    } else {
        phi_429_ = pow(max(((_e388.x + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e397 = phi_429_;
    if (_e388.y <= 0.04045f) {
        phi_440_ = (_e388.y * 0.07739938f);
    } else {
        phi_440_ = pow(max(((_e388.y + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e406 = phi_440_;
    if (_e388.z <= 0.04045f) {
        phi_451_ = (_e388.z * 0.07739938f);
    } else {
        phi_451_ = pow(max(((_e388.z + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e415 = phi_451_;
    global_2 = vec4<f32>((((_e154.x * _e360) * 2f) - 1f), (1f - ((_e154.y * _e367) * 2f)), _e356, 1f);
    out_u002e_var_u002e_TEXCOORD0_ = _e154;
    out_u002e_var_u002e_TEXCOORD1_ = _e77;
    out_u002e_var_u002e_TEXCOORD2_ = _e79;
    out_u002e_var_u002e_TEXCOORD3_ = vec4<f32>(_e397, _e406, _e415, _e388.w);
    out_u002e_var_u002e_TEXCOORD4_ = _e345;
    out_u002e_var_u002e_TEXCOORD5_ = _e343;
    out_u002e_var_u002e_TEXCOORD6_ = vec4<u32>(_e85, ((_e87 & 63u) | (_e71 & 2147483648u)), _e110, bitcast<u32>(_e100));
    out_u002e_var_u002e_TEXCOORD7_ = vec2<f32>(_e124, _e125);
    out_u002e_var_u002e_TEXCOORD8_ = vec2<u32>(_e81.x, _e81.y);
    return;
}

@vertex
fn vs_main(@builtin(vertex_index) param: u32, @builtin(instance_index) param_1: u32) -> VertexOutput {
    global = param;
    global_1 = param_1;
    vs_main_1();
    let _e14 = global_2;
    let _e15 = out_u002e_var_u002e_TEXCOORD0_;
    let _e16 = out_u002e_var_u002e_TEXCOORD1_;
    let _e17 = out_u002e_var_u002e_TEXCOORD2_;
    let _e18 = out_u002e_var_u002e_TEXCOORD3_;
    let _e19 = out_u002e_var_u002e_TEXCOORD4_;
    let _e20 = out_u002e_var_u002e_TEXCOORD5_;
    let _e21 = out_u002e_var_u002e_TEXCOORD6_;
    let _e22 = out_u002e_var_u002e_TEXCOORD7_;
    let _e23 = out_u002e_var_u002e_TEXCOORD8_;
    return VertexOutput(_e14, _e15, _e16, _e17, _e18, _e19, _e20, _e21, _e22, _e23);
}
