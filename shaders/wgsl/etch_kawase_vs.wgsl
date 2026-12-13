// HLSL source SHA-256 c22ec3e24b917c21eaf3d97a8857b599a244f095e875c1a7ea03c7e7add80112
struct VertexOutput {
    @builtin(position) member: vec4<f32>,
    @location(0) member_1: vec2<f32>,
}

var<private> global: u32;
var<private> global_1: vec4<f32> = vec4<f32>(0f, 0f, 0f, 1f);
var<private> out_u002e_var_u002e_TEXCOORD0_: vec2<f32>;

fn vs_main_1() {
    let _e8 = global;
    let _e12 = f32(((_e8 << u32(1u)) & 2u));
    let _e14 = f32((_e8 & 2u));
    global_1 = vec4<f32>(((_e12 * 2f) - 1f), (1f - (_e14 * 2f)), 0f, 1f);
    out_u002e_var_u002e_TEXCOORD0_ = vec2<f32>(_e12, _e14);
    return;
}

@vertex
fn vs_main(@builtin(vertex_index) param: u32) -> VertexOutput {
    global = param;
    vs_main_1();
    let _e4 = global_1;
    let _e5 = out_u002e_var_u002e_TEXCOORD0_;
    return VertexOutput(_e4, _e5);
}
