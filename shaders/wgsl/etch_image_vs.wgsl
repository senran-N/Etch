// HLSL source SHA-256 5f2141f2ebe5037886f90df7a864105612e93d593e6504bfeaf9ad9190e98ce4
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
    @location(8) @interpolate(flat) member_9: vec4<u32>,
    @location(9) @interpolate(flat) member_10: vec2<u32>,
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
var<private> out_u002e_var_u002e_TEXCOORD8_: vec4<u32>;
var<private> out_u002e_var_u002e_TEXCOORD9_: vec2<u32>;

fn vs_main_1() {
    var kCorners: array<vec2<f32>, 6>;
    var phi_142_: f32;
    var phi_151_: u32;
    var phi_252_: f32;
    var phi_253_: f32;
    var phi_290_: vec4<f32>;
    var phi_299_: vec4<f32>;
    var phi_321_: vec4<f32>;
    var phi_327_: bool;
    var phi_334_: vec4<f32>;
    var phi_346_: f32;
    var phi_385_: f32;
    var phi_396_: f32;
    var phi_407_: f32;
    var phi_434_: f32;
    var phi_445_: f32;
    var phi_456_: f32;

    let _e72 = global;
    let _e73 = global_1;
    let _e75 = GlobalsVS.g_flags;
    let _e77 = ((_e75 & 16777215u) + _e73);
    let _e81 = g_prims.member[_e77].bounds;
    let _e83 = g_prims.member[_e77].clip;
    let _e85 = g_prims.member[_e77].payload;
    let _e87 = g_prims.member[_e77].style;
    let _e89 = (_e87.x & 15u);
    let _e91 = (_e87.x >> u32(4u));
    let _e97 = ((_e87.x & 262144u) != 0u);
    if _e97 {
        phi_142_ = 0f;
    } else {
        phi_142_ = (f32(((_e87.x >> u32(20u)) & 4095u)) * select(0.25f, -0.25f, ((_e87.x & 524288u) != 0u)));
    }
    let _e107 = phi_142_;
    if _e97 {
        phi_151_ = ((_e87.x >> u32(20u)) | (((_e87.x >> u32(14u)) & 15u) << u32(12u)));
    } else {
        phi_151_ = 0u;
    }
    let _e117 = phi_151_;
    let _e136 = (_e87.w >> u32(16u));
    let _e152 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e136 & 65535u)).x), ((((_e136 & 32768u) << u32(16u)) | 2139095040u) | ((_e136 & 1023u) << u32(13u))), ((_e136 & 32767u) > 31744u)));
    let _e171 = (_e85.z >> u32(16u));
    let _e206 = (_e85.w >> u32(16u));
    let _e223 = (_e89 == 14u);
    if _e223 {
        phi_253_ = 0f;
    } else {
        phi_252_ = 1f;
        if (_e89 == 13u) {
            phi_252_ = max(1f, ((_e152 * 0.5f) + 1f));
        }
        let _e229 = phi_252_;
        phi_253_ = _e229;
    }
    let _e231 = phi_253_;
    kCorners = array<vec2<f32>, 6>(vec2<f32>(0f, 0f), vec2<f32>(1f, 0f), vec2<f32>(1f, 1f), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f), vec2<f32>(0f, 1f));
    let _e234 = kCorners[(_e72 % 6u)];
    let _e235 = _e81.xy;
    let _e236 = vec2(_e231);
    let _e240 = max((_e235 - _e236), (_e83.xy - vec2<f32>(1f, 1f)));
    let _e248 = mix(_e240, max(min(((_e235 + _e81.zw) + _e236), (_e83.zw + vec2<f32>(1f, 1f))), _e240), _e234);
    let _e249 = (_e89 == 3u);
    if _e249 {
        let _e280 = (vec2<f32>(f32((_e85.x & 65535u)), f32(((_e85.x >> u32(16u)) & 65535u))) * 0.000015259022f);
        let _e289 = (vec2<f32>(f32((_e85.y & 65535u)), f32(((_e85.y >> u32(16u)) & 65535u))) * 0.000015259022f);
        phi_321_ = vec4<f32>(_e280.x, _e280.y, _e289.x, _e289.y);
    } else {
        if (_e89 == 5u) {
            let _e263 = GlobalsVS.g_inv_viewport_size;
            phi_299_ = vec4<f32>(_e263.x, _e263.y, (1f - bitcast<f32>(_e85.x)), 0f);
        } else {
            phi_290_ = vec4<f32>(0f, 0f, 1f, 1f);
            if _e223 {
                let _e252 = GlobalsVS.g_inv_viewport_size;
                phi_290_ = vec4<f32>(_e252.x, _e252.y, bitcast<f32>(_e85.x), f32(_e85.y));
            }
            let _e261 = phi_290_;
            phi_299_ = _e261;
        }
        let _e271 = phi_299_;
        phi_321_ = _e271;
    }
    let _e296 = phi_321_;
    phi_327_ = false;
    if _e249 {
        phi_327_ = ((_e91 & 32u) != 0u);
    }
    let _e301 = phi_327_;
    phi_334_ = vec4<f32>(0f, 0f, bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e87.w & 65535u)).x), ((((_e87.w & 32768u) << u32(16u)) | 2139095040u) | ((_e87.w & 1023u) << u32(13u))), ((_e87.w & 32767u) > 31744u))), _e152);
    if _e301 {
        phi_334_ = vec4<f32>(bitcast<f32>(_e87.z), bitcast<f32>(_e87.w), 0f, 1f);
    }
    let _e307 = phi_334_;
    if ((_e75 & 1073741824u) != 0u) {
        let _e312 = g_prim_depths.member[_e77];
        phi_346_ = (1f - (f32((_e312 + 1u)) * 0.00000011920929f));
    } else {
        phi_346_ = 0f;
    }
    let _e318 = phi_346_;
    let _e322 = GlobalsVS.g_inv_viewport_size[0i];
    let _e329 = GlobalsVS.g_inv_viewport_size[1i];
    let _e351 = (vec4<f32>(f32((_e87.y & 255u)), f32(((_e87.y >> u32(8u)) & 255u)), f32(((_e87.y >> u32(16u)) & 255u)), f32(((_e87.y >> u32(24u)) & 255u))) * 0.003921569f);
    if (_e351.x <= 0.04045f) {
        phi_385_ = (_e351.x * 0.07739938f);
    } else {
        phi_385_ = pow(max(((_e351.x + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e360 = phi_385_;
    if (_e351.y <= 0.04045f) {
        phi_396_ = (_e351.y * 0.07739938f);
    } else {
        phi_396_ = pow(max(((_e351.y + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e369 = phi_396_;
    if (_e351.z <= 0.04045f) {
        phi_407_ = (_e351.z * 0.07739938f);
    } else {
        phi_407_ = pow(max(((_e351.z + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e378 = phi_407_;
    let _e397 = (vec4<f32>(f32((_e87.z & 255u)), f32(((_e87.z >> u32(8u)) & 255u)), f32(((_e87.z >> u32(16u)) & 255u)), f32(((_e87.z >> u32(24u)) & 255u))) * 0.003921569f);
    if (_e397.x <= 0.04045f) {
        phi_434_ = (_e397.x * 0.07739938f);
    } else {
        phi_434_ = pow(max(((_e397.x + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e406 = phi_434_;
    if (_e397.y <= 0.04045f) {
        phi_445_ = (_e397.y * 0.07739938f);
    } else {
        phi_445_ = pow(max(((_e397.y + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e415 = phi_445_;
    if (_e397.z <= 0.04045f) {
        phi_456_ = (_e397.z * 0.07739938f);
    } else {
        phi_456_ = pow(max(((_e397.z + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e424 = phi_456_;
    global_2 = vec4<f32>((((_e248.x * _e322) * 2f) - 1f), (1f - ((_e248.y * _e329) * 2f)), _e318, 1f);
    out_u002e_var_u002e_TEXCOORD0_ = _e248;
    out_u002e_var_u002e_TEXCOORD1_ = _e81;
    out_u002e_var_u002e_TEXCOORD2_ = _e83;
    out_u002e_var_u002e_TEXCOORD3_ = vec4<f32>(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e85.z & 65535u)).x), ((((_e85.z & 32768u) << u32(16u)) | 2139095040u) | ((_e85.z & 1023u) << u32(13u))), ((_e85.z & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e171 & 65535u)).x), ((((_e171 & 32768u) << u32(16u)) | 2139095040u) | ((_e171 & 1023u) << u32(13u))), ((_e171 & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e85.w & 65535u)).x), ((((_e85.w & 32768u) << u32(16u)) | 2139095040u) | ((_e85.w & 1023u) << u32(13u))), ((_e85.w & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e206 & 65535u)).x), ((((_e206 & 32768u) << u32(16u)) | 2139095040u) | ((_e206 & 1023u) << u32(13u))), ((_e206 & 32767u) > 31744u))));
    out_u002e_var_u002e_TEXCOORD4_ = vec4<f32>(_e360, _e369, _e378, _e351.w);
    out_u002e_var_u002e_TEXCOORD5_ = vec4<f32>(_e406, _e415, _e424, _e397.w);
    out_u002e_var_u002e_TEXCOORD6_ = _e296;
    out_u002e_var_u002e_TEXCOORD7_ = _e307;
    out_u002e_var_u002e_TEXCOORD8_ = vec4<u32>(_e89, ((_e91 & 63u) | (_e75 & 2147483648u)), ((_e87.x >> u32(10u)) & 15u), bitcast<u32>(_e107));
    out_u002e_var_u002e_TEXCOORD9_ = vec2<u32>(_e117, _e85.y);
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
