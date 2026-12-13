// HLSL source SHA-256 68a887db8c6f4211a34aface6b9ace1298eb875bdf6435c00eb50ea6e7dac17a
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
    @location(9) @interpolate(flat) member_10: vec2<f32>,
    @location(10) @interpolate(flat) member_11: vec4<u32>,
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
var<private> out_u002e_var_u002e_TEXCOORD9_: vec2<f32>;
var<private> out_u002e_var_u002e_TEXCOORD10_: vec4<u32>;

fn vs_main_1() {
    var kCorners: array<vec2<f32>, 6>;
    var phi_136_: f32;
    var phi_145_: u32;
    var phi_251_: f32;
    var phi_252_: f32;
    var phi_270_: bool;
    var phi_276_: f32;
    var phi_277_: f32;
    var phi_299_: vec2<f32>;
    var phi_300_: vec2<f32>;
    var phi_304_: vec2<f32>;
    var phi_349_: f32;
    var phi_360_: f32;
    var phi_371_: f32;
    var phi_405_: vec2<f32>;
    var phi_406_: vec4<f32>;
    var phi_439_: u32;
    var phi_440_: vec2<f32>;
    var phi_441_: vec4<f32>;
    var phi_489_: u32;
    var phi_490_: vec2<f32>;
    var phi_491_: vec2<f32>;
    var phi_492_: vec4<f32>;
    var phi_504_: f32;
    var phi_543_: f32;
    var phi_554_: f32;
    var phi_565_: f32;
    var phi_592_: f32;
    var phi_603_: f32;
    var phi_614_: f32;

    let _e71 = global;
    let _e72 = global_1;
    let _e74 = GlobalsVS.g_flags;
    let _e76 = ((_e74 & 16777215u) + _e72);
    let _e80 = g_prims.member[_e76].bounds;
    let _e82 = g_prims.member[_e76].clip;
    let _e84 = g_prims.member[_e76].payload;
    let _e86 = g_prims.member[_e76].style;
    let _e88 = (_e86.x & 15u);
    let _e90 = (_e86.x >> u32(4u));
    let _e93 = ((_e86.x & 262144u) != 0u);
    if _e93 {
        phi_136_ = 0f;
    } else {
        phi_136_ = (f32(((_e86.x >> u32(20u)) & 4095u)) * select(0.25f, -0.25f, ((_e86.x & 524288u) != 0u)));
    }
    let _e103 = phi_136_;
    if _e93 {
        phi_145_ = ((_e86.x >> u32(20u)) | (((_e86.x >> u32(14u)) & 15u) << u32(12u)));
    } else {
        phi_145_ = 0u;
    }
    let _e113 = phi_145_;
    let _e132 = (_e86.w >> u32(16u));
    let _e148 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e132 & 65535u)).x), ((((_e132 & 32768u) << u32(16u)) | 2139095040u) | ((_e132 & 1023u) << u32(13u))), ((_e132 & 32767u) > 31744u)));
    let _e149 = vec2<f32>(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e86.w & 65535u)).x), ((((_e86.w & 32768u) << u32(16u)) | 2139095040u) | ((_e86.w & 1023u) << u32(13u))), ((_e86.w & 32767u) > 31744u))), _e148);
    let _e168 = (_e84.z >> u32(16u));
    let _e203 = (_e84.w >> u32(16u));
    let _e222 = select(1f, 0f, ((_e74 & 536870912u) != 0u));
    let _e223 = (_e88 == 1u);
    phi_252_ = _e222;
    if _e223 {
        if ((_e90 & 1u) != 0u) {
            phi_251_ = 1f;
        } else {
            phi_251_ = ((max(_e148, 0.5f) * 2f) + 2f);
        }
        let _e230 = phi_251_;
        phi_252_ = _e230;
    }
    let _e232 = phi_252_;
    kCorners = array<vec2<f32>, 6>(vec2<f32>(0f, 0f), vec2<f32>(1f, 0f), vec2<f32>(1f, 1f), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f), vec2<f32>(0f, 1f));
    let _e235 = kCorners[(_e71 % 6u)];
    let _e236 = _e80.xy;
    let _e237 = vec2(_e232);
    let _e239 = _e80.zw;
    let _e242 = (_e88 == 10u);
    if _e242 {
        phi_277_ = _e148;
    } else {
        phi_270_ = false;
        if _e223 {
            phi_270_ = (_e86.z != 0u);
        }
        let _e246 = phi_270_;
        if _e246 {
            phi_276_ = bitcast<f32>(_e86.z);
        } else {
            phi_276_ = 0f;
        }
        let _e250 = phi_276_;
        phi_277_ = _e250;
    }
    let _e252 = phi_277_;
    let _e253 = cos(_e252);
    let _e254 = sin(_e252);
    phi_299_ = ((_e236 + _e239) + _e237);
    phi_300_ = (_e236 - _e237);
    if (_e252 != 0f) {
        let _e256 = (_e239 * 0.5f);
        let _e257 = abs(_e253);
        let _e260 = abs(_e254);
        let _e268 = (vec2<f32>(((_e257 * _e256.x) + (_e260 * _e256.y)), ((_e260 * _e256.x) + (_e257 * _e256.y))) + _e237);
        let _e269 = (_e236 + _e256);
        phi_299_ = (_e269 + _e268);
        phi_300_ = (_e269 - _e268);
    }
    let _e273 = phi_299_;
    let _e275 = phi_300_;
    phi_304_ = _e149;
    if _e242 {
        phi_304_ = vec2<f32>(_e149.x, 1f);
    }
    let _e280 = phi_304_;
    let _e282 = vec2(_e222);
    let _e284 = max(_e275, (_e82.xy - _e282));
    let _e289 = mix(_e284, max(min(_e273, (_e82.zw + _e282)), _e284), _e235);
    if _e223 {
        let _e440 = (_e84.x >> u32(16u));
        phi_489_ = 0u;
        phi_490_ = vec2<f32>(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e84.y & 65535u)).x), ((((_e84.y & 32768u) << u32(16u)) | 2139095040u) | ((_e84.y & 1023u) << u32(13u))), ((_e84.y & 32767u) > 31744u))), _e280.y);
        phi_491_ = vec2<f32>(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e84.x & 65535u)).x), ((((_e84.x & 32768u) << u32(16u)) | 2139095040u) | ((_e84.x & 1023u) << u32(13u))), ((_e84.x & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e440 & 65535u)).x), ((((_e440 & 32768u) << u32(16u)) | 2139095040u) | ((_e440 & 1023u) << u32(13u))), ((_e440 & 32767u) > 31744u))));
        phi_492_ = vec4<f32>(0f, 0f, 0f, 0f);
    } else {
        let _e290 = (_e90 & 3u);
        if (_e290 == 3u) {
            let _e398 = (_e84.y >> u32(16u));
            phi_439_ = _e84.x;
            phi_440_ = vec2<f32>(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e84.y & 65535u)).x), ((((_e84.y & 32768u) << u32(16u)) | 2139095040u) | ((_e84.y & 1023u) << u32(13u))), ((_e84.y & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e398 & 65535u)).x), ((((_e398 & 32768u) << u32(16u)) | 2139095040u) | ((_e398 & 1023u) << u32(13u))), ((_e398 & 32767u) > 31744u))));
            phi_441_ = vec4<f32>(0f, 0f, 0f, 0f);
        } else {
            phi_405_ = vec2<f32>(0f, 1f);
            phi_406_ = vec4<f32>(0f, 0f, 0f, 0f);
            if (_e290 != 0u) {
                let _e309 = (vec4<f32>(f32((_e84.x & 255u)), f32(((_e84.x >> u32(8u)) & 255u)), f32(((_e84.x >> u32(16u)) & 255u)), f32(((_e84.x >> u32(24u)) & 255u))) * 0.003921569f);
                if (_e309.x <= 0.04045f) {
                    phi_349_ = (_e309.x * 0.07739938f);
                } else {
                    phi_349_ = pow(max(((_e309.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                }
                let _e318 = phi_349_;
                if (_e309.y <= 0.04045f) {
                    phi_360_ = (_e309.y * 0.07739938f);
                } else {
                    phi_360_ = pow(max(((_e309.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                }
                let _e327 = phi_360_;
                if (_e309.z <= 0.04045f) {
                    phi_371_ = (_e309.z * 0.07739938f);
                } else {
                    phi_371_ = pow(max(((_e309.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                }
                let _e336 = phi_371_;
                let _e357 = (_e84.y >> u32(16u));
                phi_405_ = vec2<f32>(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e84.y & 65535u)).x), ((((_e84.y & 32768u) << u32(16u)) | 2139095040u) | ((_e84.y & 1023u) << u32(13u))), ((_e84.y & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e357 & 65535u)).x), ((((_e357 & 32768u) << u32(16u)) | 2139095040u) | ((_e357 & 1023u) << u32(13u))), ((_e357 & 32767u) > 31744u))));
                phi_406_ = vec4<f32>(_e318, _e327, _e336, _e309.w);
            }
            let _e376 = phi_405_;
            let _e378 = phi_406_;
            phi_439_ = 0u;
            phi_440_ = _e376;
            phi_441_ = _e378;
        }
        let _e417 = phi_439_;
        let _e419 = phi_440_;
        let _e421 = phi_441_;
        phi_489_ = _e417;
        phi_490_ = _e280;
        phi_491_ = _e419;
        phi_492_ = _e421;
    }
    let _e479 = phi_489_;
    let _e481 = phi_490_;
    let _e483 = phi_491_;
    let _e485 = phi_492_;
    if ((_e74 & 1073741824u) != 0u) {
        let _e490 = g_prim_depths.member[_e76];
        phi_504_ = (1f - (f32((_e490 + 1u)) * 0.00000011920929f));
    } else {
        phi_504_ = 0f;
    }
    let _e496 = phi_504_;
    let _e500 = GlobalsVS.g_inv_viewport_size[0i];
    let _e507 = GlobalsVS.g_inv_viewport_size[1i];
    let _e529 = (vec4<f32>(f32((_e86.y & 255u)), f32(((_e86.y >> u32(8u)) & 255u)), f32(((_e86.y >> u32(16u)) & 255u)), f32(((_e86.y >> u32(24u)) & 255u))) * 0.003921569f);
    if (_e529.x <= 0.04045f) {
        phi_543_ = (_e529.x * 0.07739938f);
    } else {
        phi_543_ = pow(max(((_e529.x + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e538 = phi_543_;
    if (_e529.y <= 0.04045f) {
        phi_554_ = (_e529.y * 0.07739938f);
    } else {
        phi_554_ = pow(max(((_e529.y + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e547 = phi_554_;
    if (_e529.z <= 0.04045f) {
        phi_565_ = (_e529.z * 0.07739938f);
    } else {
        phi_565_ = pow(max(((_e529.z + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e556 = phi_565_;
    let _e575 = (vec4<f32>(f32((_e86.z & 255u)), f32(((_e86.z >> u32(8u)) & 255u)), f32(((_e86.z >> u32(16u)) & 255u)), f32(((_e86.z >> u32(24u)) & 255u))) * 0.003921569f);
    if (_e575.x <= 0.04045f) {
        phi_592_ = (_e575.x * 0.07739938f);
    } else {
        phi_592_ = pow(max(((_e575.x + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e584 = phi_592_;
    if (_e575.y <= 0.04045f) {
        phi_603_ = (_e575.y * 0.07739938f);
    } else {
        phi_603_ = pow(max(((_e575.y + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e593 = phi_603_;
    if (_e575.z <= 0.04045f) {
        phi_614_ = (_e575.z * 0.07739938f);
    } else {
        phi_614_ = pow(max(((_e575.z + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e602 = phi_614_;
    global_2 = vec4<f32>((((_e289.x * _e500) * 2f) - 1f), (1f - ((_e289.y * _e507) * 2f)), _e496, 1f);
    out_u002e_var_u002e_TEXCOORD0_ = _e289;
    out_u002e_var_u002e_TEXCOORD1_ = _e80;
    out_u002e_var_u002e_TEXCOORD2_ = _e82;
    out_u002e_var_u002e_TEXCOORD3_ = vec4<f32>(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e84.z & 65535u)).x), ((((_e84.z & 32768u) << u32(16u)) | 2139095040u) | ((_e84.z & 1023u) << u32(13u))), ((_e84.z & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e168 & 65535u)).x), ((((_e168 & 32768u) << u32(16u)) | 2139095040u) | ((_e168 & 1023u) << u32(13u))), ((_e168 & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e84.w & 65535u)).x), ((((_e84.w & 32768u) << u32(16u)) | 2139095040u) | ((_e84.w & 1023u) << u32(13u))), ((_e84.w & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e203 & 65535u)).x), ((((_e203 & 32768u) << u32(16u)) | 2139095040u) | ((_e203 & 1023u) << u32(13u))), ((_e203 & 32767u) > 31744u))));
    out_u002e_var_u002e_TEXCOORD4_ = vec4<f32>(_e538, _e547, _e556, _e529.w);
    out_u002e_var_u002e_TEXCOORD5_ = _e485;
    out_u002e_var_u002e_TEXCOORD6_ = vec4<f32>(_e584, _e593, _e602, _e575.w);
    out_u002e_var_u002e_TEXCOORD7_ = vec4<f32>(_e483.x, _e483.y, _e481.x, _e481.y);
    out_u002e_var_u002e_TEXCOORD8_ = vec4<u32>(_e88, ((_e90 & 63u) | (_e74 & 2684354560u)), _e113, bitcast<u32>(_e103));
    out_u002e_var_u002e_TEXCOORD9_ = vec2<f32>(_e253, _e254);
    out_u002e_var_u002e_TEXCOORD10_ = vec4<u32>(_e479, 0u, 0u, 0u);
    return;
}

@vertex
fn vs_main(@builtin(vertex_index) param: u32, @builtin(instance_index) param_1: u32) -> VertexOutput {
    global = param;
    global_1 = param_1;
    vs_main_1();
    let _e16 = global_2;
    let _e17 = out_u002e_var_u002e_TEXCOORD0_;
    let _e18 = out_u002e_var_u002e_TEXCOORD1_;
    let _e19 = out_u002e_var_u002e_TEXCOORD2_;
    let _e20 = out_u002e_var_u002e_TEXCOORD3_;
    let _e21 = out_u002e_var_u002e_TEXCOORD4_;
    let _e22 = out_u002e_var_u002e_TEXCOORD5_;
    let _e23 = out_u002e_var_u002e_TEXCOORD6_;
    let _e24 = out_u002e_var_u002e_TEXCOORD7_;
    let _e25 = out_u002e_var_u002e_TEXCOORD8_;
    let _e26 = out_u002e_var_u002e_TEXCOORD9_;
    let _e27 = out_u002e_var_u002e_TEXCOORD10_;
    return VertexOutput(_e16, _e17, _e18, _e19, _e20, _e21, _e22, _e23, _e24, _e25, _e26, _e27);
}
