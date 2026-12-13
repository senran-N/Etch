// HLSL source SHA-256 c22ec3e24b917c21eaf3d97a8857b599a244f095e875c1a7ea03c7e7add80112
struct type_u002e_KawaseFS {
    g_texel_size: vec2<f32>,
    g_offset: f32,
    g_mode: u32,
    g_bloom: vec4<f32>,
}

@group(2) @binding(0)
var g_src_tex: texture_2d<f32>;
@group(2) @binding(1)
var g_src_smp: sampler;
@group(3) @binding(0)
var<uniform> KawaseFS: type_u002e_KawaseFS;
var<private> in_u002e_var_u002e_TEXCOORD0_1: vec2<f32>;
var<private> out_u002e_var_u002e_SV_Target0_: vec4<f32>;

fn ps_main_1() {
    var phi_242_: f32;
    var phi_253_: f32;
    var phi_264_: f32;
    var phi_267_: vec3<f32>;
    var phi_272_: vec4<f32>;

    let _e33 = in_u002e_var_u002e_TEXCOORD0_1;
    switch i32(0u) {
        default: {
            let _e36 = KawaseFS.g_mode;
            if (_e36 == 3u) {
                let _e38 = textureSampleLevel(g_src_tex, g_src_smp, _e33, 0f);
                let _e39 = _e38.xyz;
                let _e43 = KawaseFS.g_bloom[0i];
                let _e48 = clamp(((dot(_e39, vec3<f32>(0.2126f, 0.7152f, 0.0722f)) - _e43) / max((1f - _e43), 0.001f)), 0f, 1f);
                let _e49 = (_e39 * _e48);
                phi_272_ = vec4<f32>(_e49.x, _e49.y, _e49.z, (max(_e38.x, max(_e38.y, _e38.z)) * _e48));
                break;
            }
            if (_e36 == 4u) {
                let _e61 = textureSampleLevel(g_src_tex, g_src_smp, _e33, 0f);
                let _e64 = KawaseFS.g_bloom[1i];
                phi_272_ = (_e61 * _e64);
                break;
            }
            if (_e36 == 0u) {
                let _e68 = KawaseFS.g_texel_size;
                let _e70 = KawaseFS.g_offset;
                let _e71 = (_e68 * _e70);
                let _e72 = textureSampleLevel(g_src_tex, g_src_smp, _e33, 0f);
                let _e75 = -(_e71.x);
                let _e77 = -(_e71.y);
                let _e80 = textureSampleLevel(g_src_tex, g_src_smp, (_e33 + vec2<f32>(_e75, _e77)), 0f);
                let _e84 = textureSampleLevel(g_src_tex, g_src_smp, (_e33 + vec2<f32>(_e71.x, _e77)), 0f);
                let _e88 = textureSampleLevel(g_src_tex, g_src_smp, (_e33 + vec2<f32>(_e75, _e71.y)), 0f);
                let _e91 = textureSampleLevel(g_src_tex, g_src_smp, (_e33 + _e71), 0f);
                phi_272_ = ((((((_e72 * 4f) + _e80) + _e84) + _e88) + _e91) * 0.125f);
                break;
            }
            if (_e36 == 1u) {
                let _e96 = KawaseFS.g_texel_size;
                let _e98 = KawaseFS.g_offset;
                let _e99 = (_e96 * _e98);
                let _e101 = -(_e99.x);
                let _e105 = textureSampleLevel(g_src_tex, g_src_smp, (_e33 + vec2<f32>((_e99.x * -2f), 0f)), 0f);
                let _e109 = textureSampleLevel(g_src_tex, g_src_smp, (_e33 + vec2<f32>(_e101, _e99.y)), 0f);
                let _e115 = textureSampleLevel(g_src_tex, g_src_smp, (_e33 + vec2<f32>(0f, (_e99.y * 2f))), 0f);
                let _e118 = textureSampleLevel(g_src_tex, g_src_smp, (_e33 + _e99), 0f);
                let _e124 = textureSampleLevel(g_src_tex, g_src_smp, (_e33 + vec2<f32>((_e99.x * 2f), 0f)), 0f);
                let _e126 = -(_e99.y);
                let _e129 = textureSampleLevel(g_src_tex, g_src_smp, (_e33 + vec2<f32>(_e99.x, _e126)), 0f);
                let _e135 = textureSampleLevel(g_src_tex, g_src_smp, (_e33 + vec2<f32>(0f, (_e99.y * -2f))), 0f);
                let _e139 = textureSampleLevel(g_src_tex, g_src_smp, (_e33 + vec2<f32>(_e101, _e126)), 0f);
                phi_272_ = ((((((((_e105 + (_e109 * 2f)) + _e115) + (_e118 * 2f)) + _e124) + (_e129 * 2f)) + _e135) + (_e139 * 2f)) * 0.083333336f);
                break;
            }
            let _e143 = textureSampleLevel(g_src_tex, g_src_smp, _e33, 0f);
            phi_267_ = vec3<f32>(0f, 0f, 0f);
            if (_e143.w > 0.00001f) {
                let _e149 = clamp((_e143.xyz / vec3(_e143.w)), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                if (_e149.x <= 0.0031308f) {
                    phi_242_ = (_e149.x * 12.92f);
                } else {
                    phi_242_ = ((1.055f * pow(max(_e149.x, 0f), 0.41666666f)) - 0.055f);
                }
                let _e158 = phi_242_;
                if (_e149.y <= 0.0031308f) {
                    phi_253_ = (_e149.y * 12.92f);
                } else {
                    phi_253_ = ((1.055f * pow(max(_e149.y, 0f), 0.41666666f)) - 0.055f);
                }
                let _e167 = phi_253_;
                if (_e149.z <= 0.0031308f) {
                    phi_264_ = (_e149.z * 12.92f);
                } else {
                    phi_264_ = ((1.055f * pow(max(_e149.z, 0f), 0.41666666f)) - 0.055f);
                }
                let _e176 = phi_264_;
                phi_267_ = (vec3<f32>(_e158, _e167, _e176) * _e143.w);
            }
            let _e180 = phi_267_;
            phi_272_ = vec4<f32>(_e180.x, _e180.y, _e180.z, _e143.w);
            break;
        }
    }
    let _e186 = phi_272_;
    out_u002e_var_u002e_SV_Target0_ = _e186;
    return;
}

@fragment
fn ps_main(@location(0) in_u002e_var_u002e_TEXCOORD0_: vec2<f32>) -> @location(0) vec4<f32> {
    in_u002e_var_u002e_TEXCOORD0_1 = in_u002e_var_u002e_TEXCOORD0_;
    ps_main_1();
    let _e3 = out_u002e_var_u002e_SV_Target0_;
    return _e3;
}
