// HLSL source SHA-256 79489f8d572e0de2bc46835f1a60b1f07ffa925f958a38bbafdd9f63fd7e42ef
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
    @location(1) member_2: vec2<f32>,
    @location(2) @interpolate(flat) member_3: vec4<f32>,
    @location(3) @interpolate(flat) member_4: vec4<f32>,
    @location(4) @interpolate(flat) member_5: vec4<u32>,
    @location(5) @interpolate(flat) member_6: vec4<f32>,
    @location(6) @interpolate(flat) member_7: vec4<f32>,
    @location(7) @interpolate(flat) member_8: vec4<f32>,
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
var<private> out_u002e_var_u002e_TEXCOORD1_: vec2<f32>;
var<private> out_u002e_var_u002e_TEXCOORD2_: vec4<f32>;
var<private> out_u002e_var_u002e_TEXCOORD3_: vec4<f32>;
var<private> out_u002e_var_u002e_TEXCOORD4_: vec4<u32>;
var<private> out_u002e_var_u002e_TEXCOORD5_: vec4<f32>;
var<private> out_u002e_var_u002e_TEXCOORD6_: vec4<f32>;
var<private> out_u002e_var_u002e_TEXCOORD7_: vec4<f32>;

fn vs_main_1() {
    var kCorners: array<vec2<f32>, 6>;
    var phi_138_: f32;
    var phi_147_: u32;
    var phi_206_: f32;
    var phi_217_: f32;
    var phi_228_: f32;
    var phi_263_: f32;
    var phi_274_: f32;
    var phi_285_: f32;
    var phi_319_: vec2<f32>;
    var phi_320_: vec4<f32>;
    var phi_332_: f32;

    let _e73 = global;
    let _e74 = global_1;
    let _e76 = GlobalsVS.g_flags;
    let _e78 = ((_e76 & 16777215u) + _e74);
    let _e82 = g_prims.member[_e78].bounds;
    let _e84 = g_prims.member[_e78].clip;
    let _e86 = g_prims.member[_e78].payload;
    let _e88 = g_prims.member[_e78].style;
    let _e91 = (_e88.x >> u32(4u));
    let _e94 = ((_e88.x & 262144u) != 0u);
    if _e94 {
        phi_138_ = 0f;
    } else {
        phi_138_ = (f32(((_e88.x >> u32(20u)) & 4095u)) * select(0.25f, -0.25f, ((_e88.x & 524288u) != 0u)));
    }
    let _e104 = phi_138_;
    if _e94 {
        phi_147_ = ((_e88.x >> u32(20u)) | (((_e88.x >> u32(14u)) & 15u) << u32(12u)));
    } else {
        phi_147_ = 0u;
    }
    let _e114 = phi_147_;
    kCorners = array<vec2<f32>, 6>(vec2<f32>(0f, 0f), vec2<f32>(1f, 0f), vec2<f32>(1f, 1f), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f), vec2<f32>(0f, 1f));
    let _e117 = kCorners[(_e73 % 6u)];
    let _e118 = _e82.xy;
    let _e120 = max(_e82.zw, vec2<f32>(0.0001f, 0.0001f));
    let _e123 = max(_e118, (_e84.xy - vec2<f32>(1f, 1f)));
    let _e129 = mix(_e123, max(min((_e118 + _e120), (_e84.zw + vec2<f32>(1f, 1f))), _e123), _e117);
    let _e167 = (vec4<f32>(f32((_e88.y & 255u)), f32(((_e88.y >> u32(8u)) & 255u)), f32(((_e88.y >> u32(16u)) & 255u)), f32(((_e88.y >> u32(24u)) & 255u))) * 0.003921569f);
    if (_e167.x <= 0.04045f) {
        phi_206_ = (_e167.x * 0.07739938f);
    } else {
        phi_206_ = pow(max(((_e167.x + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e176 = phi_206_;
    if (_e167.y <= 0.04045f) {
        phi_217_ = (_e167.y * 0.07739938f);
    } else {
        phi_217_ = pow(max(((_e167.y + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e185 = phi_217_;
    if (_e167.z <= 0.04045f) {
        phi_228_ = (_e167.z * 0.07739938f);
    } else {
        phi_228_ = pow(max(((_e167.z + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e194 = phi_228_;
    let _e196 = vec4<f32>(_e176, _e185, _e194, _e167.w);
    phi_319_ = vec2<f32>(0f, 0f);
    phi_320_ = vec4<f32>(0f, 0f, 0f, 0f);
    if ((_e91 & 33u) == 1u) {
        let _e219 = (vec4<f32>(f32((_e88.z & 255u)), f32(((_e88.z >> u32(8u)) & 255u)), f32(((_e88.z >> u32(16u)) & 255u)), f32(((_e88.z >> u32(24u)) & 255u))) * 0.003921569f);
        if (_e219.x <= 0.04045f) {
            phi_263_ = (_e219.x * 0.07739938f);
        } else {
            phi_263_ = pow(max(((_e219.x + 0.055f) * 0.94786733f), 0f), 2.4f);
        }
        let _e228 = phi_263_;
        if (_e219.y <= 0.04045f) {
            phi_274_ = (_e219.y * 0.07739938f);
        } else {
            phi_274_ = pow(max(((_e219.y + 0.055f) * 0.94786733f), 0f), 2.4f);
        }
        let _e237 = phi_274_;
        if (_e219.z <= 0.04045f) {
            phi_285_ = (_e219.z * 0.07739938f);
        } else {
            phi_285_ = pow(max(((_e219.z + 0.055f) * 0.94786733f), 0f), 2.4f);
        }
        let _e246 = phi_285_;
        let _e267 = (_e86.w >> u32(16u));
        phi_319_ = vec2<f32>(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e86.w & 65535u)).x), ((((_e86.w & 32768u) << u32(16u)) | 2139095040u) | ((_e86.w & 1023u) << u32(13u))), ((_e86.w & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e267 & 65535u)).x), ((((_e267 & 32768u) << u32(16u)) | 2139095040u) | ((_e267 & 1023u) << u32(13u))), ((_e267 & 32767u) > 31744u))));
        phi_320_ = vec4<f32>(_e228, _e237, _e246, _e219.w);
    }
    let _e286 = phi_319_;
    let _e288 = phi_320_;
    if ((_e76 & 1073741824u) != 0u) {
        let _e293 = g_prim_depths.member[_e78];
        phi_332_ = (1f - (f32((_e293 + 1u)) * 0.00000011920929f));
    } else {
        phi_332_ = 0f;
    }
    let _e299 = phi_332_;
    let _e303 = GlobalsVS.g_inv_viewport_size[0i];
    let _e310 = GlobalsVS.g_inv_viewport_size[1i];
    global_2 = vec4<f32>((((_e129.x * _e303) * 2f) - 1f), (1f - ((_e129.y * _e310) * 2f)), _e299, 1f);
    out_u002e_var_u002e_TEXCOORD0_ = _e129;
    out_u002e_var_u002e_TEXCOORD1_ = mix((vec2<f32>(f32((_e86.x & 65535u)), f32(((_e86.x >> u32(16u)) & 65535u))) * 0.000015259022f), (vec2<f32>(f32((_e86.y & 65535u)), f32(((_e86.y >> u32(16u)) & 65535u))) * 0.000015259022f), clamp(((_e129 - _e118) / _e120), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f)));
    out_u002e_var_u002e_TEXCOORD2_ = _e84;
    out_u002e_var_u002e_TEXCOORD3_ = vec4<f32>(bitcast<f32>(_e88.z), bitcast<f32>(_e88.w), _e167.w, pow(clamp(dot(_e196.xyz, vec3<f32>(0.2126f, 0.7152f, 0.0722f)), 0f, 1f), 0.45454544f));
    out_u002e_var_u002e_TEXCOORD4_ = vec4<u32>(((_e91 & 63u) | (_e76 & 2550136832u)), _e114, bitcast<u32>(_e104), 0u);
    out_u002e_var_u002e_TEXCOORD5_ = _e196;
    out_u002e_var_u002e_TEXCOORD6_ = _e288;
    out_u002e_var_u002e_TEXCOORD7_ = vec4<f32>(_e82.x, _e286.x, _e286.y, 0f);
    return;
}

@vertex
fn vs_main(@builtin(vertex_index) param: u32, @builtin(instance_index) param_1: u32) -> VertexOutput {
    global = param;
    global_1 = param_1;
    vs_main_1();
    let _e13 = global_2;
    let _e14 = out_u002e_var_u002e_TEXCOORD0_;
    let _e15 = out_u002e_var_u002e_TEXCOORD1_;
    let _e16 = out_u002e_var_u002e_TEXCOORD2_;
    let _e17 = out_u002e_var_u002e_TEXCOORD3_;
    let _e18 = out_u002e_var_u002e_TEXCOORD4_;
    let _e19 = out_u002e_var_u002e_TEXCOORD5_;
    let _e20 = out_u002e_var_u002e_TEXCOORD6_;
    let _e21 = out_u002e_var_u002e_TEXCOORD7_;
    return VertexOutput(_e13, _e14, _e15, _e16, _e17, _e18, _e19, _e20, _e21);
}
