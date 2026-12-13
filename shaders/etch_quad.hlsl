// Etch Dedicated Lightweight Quad / Border / Gradient / Shadow Shader (SM 6.0 HLSL -> DXIL, SPIR-V, MSL)
// Handles PrimKind::Rect, PrimKind::RotatedRect, PrimKind::Shadow with Early-Z & 64B ClipShapeGpu AlphaMask.

#include "etch_common.hlsli"

#ifdef __spirv__
[[vk::binding(0, 0)]]
#endif
StructuredBuffer<Prim> g_prims : register(t0, space0);

#ifdef __spirv__
[[vk::binding(1, 0)]]
#endif
StructuredBuffer<uint> g_prim_depths : register(t1, space0);

#ifdef __spirv__
[[vk::binding(0, 1)]]
#endif
cbuffer GlobalsVS : register(b0, space1)
{
    float2 g_viewport_size;
    float2 g_inv_viewport_size;
    float  g_dpi_scale;
    float  g_time_seconds;
    uint   g_frame_index;
    uint   g_flags;
};

ETCH_COMBINED_SAMPLER(0) Texture2D<float4> g_mask_tex : register(t0, space2);
ETCH_COMBINED_SAMPLER(0) SamplerState      g_mask_smp : register(s0, space2);

ETCH_FRAG_STORAGE(1) StructuredBuffer<ClipShapeGpu> g_clip_shapes : register(t1, space2);

struct GradientStop
{
    uint  rgba8;
    float pos;
    float p0;
    float p1;
};

ETCH_FRAG_STORAGE(2) StructuredBuffer<GradientStop> g_grad_stops : register(t2, space2);

struct VSOut
{
    float4 position        : SV_Position;
    float2 pixel_pos       : TEXCOORD0;
    nointerpolation float4 bounds       : TEXCOORD1;
    nointerpolation float4 clip         : TEXCOORD2;
    nointerpolation float4 radii        : TEXCOORD3;
    nointerpolation float4 color0       : TEXCOORD4;
    nointerpolation float4 color1       : TEXCOORD5;
    nointerpolation float4 border_color : TEXCOORD6;
    nointerpolation float4 grad_params  : TEXCOORD7; // xy = grad_dir, z = border_width, w = softness
    nointerpolation uint4  meta         : TEXCOORD8; // x = kind, y = flags, z = clip_index, w = asuint(clip_r)
    nointerpolation float2 rotation     : TEXCOORD9;
    nointerpolation uint4  grad_meta    : TEXCOORD10;
};

VSOut vs_main(uint vertex_id : SV_VertexID, uint instance_id : SV_InstanceID)
{
    uint prim_idx = (g_flags & 0x00FFFFFFu) + instance_id;
    Prim p = g_prims[prim_idx];

    uint header   = p.style.x;
    uint kind     = header & 0xFu;
    uint flags    = (header >> 4) & 0x3Fu;
    float clip_r  = (header & (1u << 18)) != 0u ? 0.0f : float((header >> 20) & 0xFFFu) * ((header & (1u << 19)) != 0u ? -0.25f : 0.25f);
    uint clip_idx = (header & (1u << 18)) != 0u ? ((header >> 20) | (((header >> 14) & 15u) << 12)) : 0u;

    float2 bw_soft = unpack_f16x2_custom(p.style.w);
    float2 r_tl_tr = unpack_f16x2_custom(p.payload.z);
    float2 r_br_bl = unpack_f16x2_custom(p.payload.w);

    bool opaque_pass = (g_flags & ETCH_GLOBAL_OPAQUE_PASS) != 0u;
    float pad = opaque_pass ? 0.0f : 1.0f;
    if (kind == ETCH_PRIM_SHADOW)
    {
        pad = ((flags & ETCH_FLAG_LINEAR_GRAD) != 0u) ? 1.0f : (max(bw_soft.y, 0.5f) * 2.0f + 2.0f);
    }

    static const float2 kCorners[6] = {
        float2(0.0f, 0.0f), float2(1.0f, 0.0f), float2(1.0f, 1.0f),
        float2(0.0f, 0.0f), float2(1.0f, 1.0f), float2(0.0f, 1.0f)
    };
    float2 corner = kCorners[vertex_id % 6u];

    float2 q_min = p.bounds.xy - pad;
    float2 q_max = p.bounds.xy + p.bounds.zw + pad;

    float angle = (kind == ETCH_PRIM_ROT_RECT)
        ? bw_soft.y
        : ((kind == ETCH_PRIM_SHADOW && p.style.z != 0u) ? asfloat(p.style.z) : 0.0f);
    float c = cos(angle), sn = sin(angle);
    if (angle != 0.0f)
    {
        float2 hs = p.bounds.zw * 0.5f;
        float2 extent = float2(abs(c) * hs.x + abs(sn) * hs.y, abs(sn) * hs.x + abs(c) * hs.y) + pad;
        float2 center = p.bounds.xy + hs;
        q_min = center - extent;
        q_max = center + extent;
    }
    if (kind == ETCH_PRIM_ROT_RECT) bw_soft.y = 1.0f;

    float clip_pad = opaque_pass ? 0.0f : 1.0f;
    q_min = max(q_min, p.clip.xy - clip_pad);
    q_max = min(q_max, p.clip.zw + clip_pad);
    q_max = max(q_max, q_min);

    float2 px = lerp(q_min, q_max, corner);

    float4 col1 = float4(0.0f, 0.0f, 0.0f, 0.0f);
    float2 grad_dir = float2(0.0f, 1.0f);
    uint grad_meta_x = 0u;
    if (kind == ETCH_PRIM_SHADOW)
    {
        grad_dir = unpack_f16x2_custom(p.payload.x);
        bw_soft.x = unpack_f16x2_custom(p.payload.y).x;
    }
    else if ((flags & (ETCH_FLAG_LINEAR_GRAD | ETCH_FLAG_RADIAL_GRAD)) == (ETCH_FLAG_LINEAR_GRAD | ETCH_FLAG_RADIAL_GRAD))
    {
        grad_meta_x = p.payload.x;
        grad_dir = unpack_f16x2_custom(p.payload.y);
    }
    else if ((flags & (ETCH_FLAG_LINEAR_GRAD | ETCH_FLAG_RADIAL_GRAD)) != 0u)
    {
        col1 = unpack_rgba8_srgb_to_linear(p.payload.x);
        grad_dir = unpack_f16x2_custom(p.payload.y);
    }

    float z = ((g_flags & ETCH_GLOBAL_USE_DEPTH) != 0u)
        ? (1.0f - float(g_prim_depths[prim_idx] + 1u) * (1.0f / 8388608.0f))
        : 0.0f;

    VSOut o;
    o.position = float4(
        px.x * g_inv_viewport_size.x * 2.0f - 1.0f,
        1.0f - px.y * g_inv_viewport_size.y * 2.0f,
        z,
        1.0f
    );
    o.pixel_pos    = px;
    o.bounds       = p.bounds;
    o.clip         = p.clip;
    o.radii        = float4(r_tl_tr.x, r_tl_tr.y, r_br_bl.x, r_br_bl.y);
    o.color0       = unpack_rgba8_srgb_to_linear(p.style.y);
    o.color1       = col1;
    o.border_color = unpack_rgba8_srgb_to_linear(p.style.z);
    o.grad_params  = float4(grad_dir.x, grad_dir.y, bw_soft.x, bw_soft.y);
    o.meta         = uint4(kind, flags | (g_flags & (ETCH_GLOBAL_MANUAL_SRGB | ETCH_GLOBAL_OPAQUE_PASS)), clip_idx, asuint(clip_r));
    o.rotation     = float2(c, sn);
    o.grad_meta    = uint4(grad_meta_x, 0u, 0u, 0u);
    return o;
}

float4 gradient_color(VSOut input, float2 norm_uv)
{
    uint flags = input.meta.y;
    float4 fill_col = input.color0;
    bool has_grad = false;
    if ((flags & (ETCH_FLAG_LINEAR_GRAD | ETCH_FLAG_RADIAL_GRAD)) == (ETCH_FLAG_LINEAR_GRAD | ETCH_FLAG_RADIAL_GRAD))
    {
        uint meta = input.grad_meta.x;
        uint stop_off = meta & 0xFFFFu;
        uint stop_cnt = clamp((meta >> 16) & 0xFu, 2u, 8u);
        uint grad_kind = (meta >> 20) & 0x3u;
        bool use_oklab = ((meta >> 22) & 1u) != 0u;
        float t = 0.0f;
        if (grad_kind == 1u)
        {
            float2 dir = input.grad_params.xy;
            float dir_len = length(dir);
            dir = (dir_len > 1e-4f) ? (dir / dir_len) : float2(0.0f, 1.0f);
            float span = max(0.5f * (abs(dir.x) + abs(dir.y)), 1e-4f);
            t = saturate(0.5f + dot(norm_uv - 0.5f, dir) / (2.0f * span));
        }
        else if (grad_kind == 2u)
        {
            t = saturate(length((norm_uv - input.grad_params.xy) * 2.0f));
        }
        else if (grad_kind == 3u)
        {
            float2 v = norm_uv - input.grad_params.xy;
            float ang0 = g_grad_stops[stop_off].p0;
            float a = ((abs(v.x) + abs(v.y)) > 1e-6f ? atan2(v.y, v.x) : 0.0f) - ang0;
            t = frac(a * (1.0f / 6.28318531f));
        }
        GradientStop s_lo = g_grad_stops[stop_off];
        GradientStop s_hi = s_lo;
        [loop] for (uint i = 1u; i < stop_cnt; ++i)
        {
            GradientStop s_cur = g_grad_stops[stop_off + i];
            s_hi = s_cur;
            if (t < s_cur.pos)
            {
                break;
            }
            s_lo = s_cur;
        }
        float4 c_lo = unpack_rgba8_srgb_to_linear(s_lo.rgba8);
        float4 c_hi = unpack_rgba8_srgb_to_linear(s_hi.rgba8);
        float denom = s_hi.pos - s_lo.pos;
        float u = (denom > 1e-6f) ? saturate((t - s_lo.pos) / denom) : ((t < s_lo.pos) ? 0.0f : 1.0f);
        if (use_oklab)
        {
            float3 lab_lo = etch_rgb_to_oklab(c_lo.rgb);
            float3 lab_hi = etch_rgb_to_oklab(c_hi.rgb);
            fill_col = float4(etch_oklab_to_rgb(lerp(lab_lo, lab_hi, u)), lerp(c_lo.a, c_hi.a, u));
        }
        else
        {
            fill_col = lerp(c_lo, c_hi, u);
        }
        has_grad = true;
    }
    else if ((flags & ETCH_FLAG_LINEAR_GRAD) != 0u)
    {
        float2 dir = input.grad_params.xy;
        float dir_len = length(dir);
        dir = (dir_len > 1e-4f) ? (dir / dir_len) : float2(0.0f, 1.0f);
        float span = max(0.5f * (abs(dir.x) + abs(dir.y)), 1e-4f);
        float t = saturate(0.5f + dot(norm_uv - 0.5f, dir) / (2.0f * span));
        fill_col = lerp(input.color0, input.color1, t);
        has_grad = true;
    }
    else if ((flags & ETCH_FLAG_RADIAL_GRAD) != 0u)
    {
        float t = saturate(length((norm_uv - 0.5f) * 2.0f));
        fill_col = lerp(input.color0, input.color1, t);
        has_grad = true;
    }
    if (has_grad)
    {
        float ign = frac(52.9829189f * frac(dot(input.pixel_pos, float2(0.06711056f, 0.00583715f))));
        float4 enc = linear_to_srgb(saturate(fill_col));
        enc.rgb = saturate(enc.rgb + (ign - 0.5f) * (1.0f / 255.0f));
        fill_col = float4(srgb_to_linear(enc).rgb, fill_col.a);
    }
    return fill_col;
}

float4 ps_main(VSOut input) : SV_Target0
{
    uint kind  = input.meta.x;
    uint flags = input.meta.y;
    float2 size      = max(input.bounds.zw, float2(1e-4f, 1e-4f));
    float2 half_size = 0.5f * size;
    float2 center    = input.bounds.xy + half_size;
    float2 p_rel     = input.pixel_pos - center;

    // Fast path: opaque Early-Z square unclipped rect (exact integer pixel quad, no SDF clip needed).
    if ((flags & ETCH_GLOBAL_OPAQUE_PASS) != 0u)
    {
        float4 fill_col = gradient_color(input, (p_rel + half_size) / size);
        float border_w = input.grad_params.z;
        float4 out_pm = float4(fill_col.rgb, 1.0f);
        if (border_w > 0.0f)
        {
            float2 q = abs(p_rel) - half_size;
            float d = max(q.x, q.y);
            float inner_cov = saturate(0.5f - (d + border_w));
            float border_t = 1.0f - inner_cov;
            float4 b_pm = float4(input.border_color.rgb, 1.0f) * (input.border_color.a * border_t);
            out_pm = b_pm + out_pm * (1.0f - b_pm.a);
        }
        if ((flags & ETCH_GLOBAL_MANUAL_SRGB) != 0u)
        {
            out_pm.rgb = linear_to_srgb3(saturate(out_pm.rgb));
        }
        return out_pm;
    }

    float clip_cov = etch_eval_clip_chain(
        input.pixel_pos, input.clip, asfloat(input.meta.w),
        (flags & ETCH_FLAG_ROUNDED_CLIP) != 0u, input.meta.z,
        g_clip_shapes, g_mask_tex, g_mask_smp);
    if (clip_cov <= 0.0f) return float4(0.0f, 0.0f, 0.0f, 0.0f);

    float2 p_local = float2(
        input.rotation.x * p_rel.x + input.rotation.y * p_rel.y,
        -input.rotation.y * p_rel.x + input.rotation.x * p_rel.y);

    float4 out_pm = float4(0.0f, 0.0f, 0.0f, 0.0f);
    if (kind == ETCH_PRIM_SHADOW)
    {
        float raw_blur = input.grad_params.w;
        bool sharp     = raw_blur <= 0.001f;
        float blur     = max(raw_blur, 1.0f);
        float sigma    = max(blur * 0.5f, 0.5f);
        float inv_s2   = 1.0f / max(sigma * 1.41421356f, 0.5f);
        bool continuous = (flags & ETCH_FLAG_ROUND_CAP) != 0u;
        if ((flags & ETCH_FLAG_LINEAR_GRAD) != 0u)
        {
            float shadow_cov = etch_eval_inset_shadow_cov(
                p_local, half_size, input.radii, input.grad_params.xy, input.grad_params.z, sharp ? -1.0f : inv_s2, continuous);
            out_pm = float4(input.color0.rgb, 1.0f) * (input.color0.a * shadow_cov);
        }
        else
        {
            float4 shadow_edge;
            float d = etch_rounded_edge(p_local, half_size, input.radii, continuous, shadow_edge);
            float outer_cov;
            if (sharp)
            {
                outer_cov = etch_pixel_coverage(d, shadow_edge);
            }
            else
            {
                float edge_cov   = 0.5f * (1.0f - erf_approx(d * inv_s2));
                float size_atten = erf_approx(half_size.x * inv_s2) * erf_approx(half_size.y * inv_s2);
                outer_cov        = saturate(edge_cov * size_atten);
            }
            float spread = input.grad_params.z;
            float2 box_half = max(half_size - spread, float2(0.0f, 0.0f));
            float4 box_rad  = max(input.radii - spread, float4(0.0f, 0.0f, 0.0f, 0.0f));
            float shadow_cov = outer_cov;
            if (box_half.x > 0.0f && box_half.y > 0.0f)
            {
                float box_cov = etch_rounded_coverage(p_local + input.grad_params.xy, box_half, box_rad, continuous);
                shadow_cov = sharp ? max(outer_cov - box_cov, 0.0f) : (outer_cov * (1.0f - box_cov));
            }
            out_pm = float4(input.color0.rgb, 1.0f) * (input.color0.a * shadow_cov);
        }
    }
    else
    {
        float4 edge;
        float d = etch_rounded_edge(p_local, half_size, input.radii, (flags & ETCH_FLAG_ROUND_CAP) != 0u, edge);
        float4 fill_col = gradient_color(input, (p_local + half_size) / size);
        float border_w  = input.grad_params.z;
        float softness  = input.grad_params.w;
        float inv_aa    = 1.0f / max(softness, 0.5f);
        float outer_cov = etch_pixel_coverage(d * inv_aa, edge);
        float inner_cov = (border_w > 0.0f) ? etch_pixel_coverage((d + border_w) * inv_aa, edge) : outer_cov;
        float border_t  = max(outer_cov - inner_cov, 0.0f);
        // Exact disjoint-area Porter-Duff over(border, fill): translucent borders blend over fill, opaque borders have zero outer halo.
        float4 b_pm = float4(input.border_color.rgb, 1.0f) * (input.border_color.a * border_t);
        float4 f_pm = float4(fill_col.rgb, 1.0f) * fill_col.a;
        out_pm      = b_pm + f_pm * (inner_cov + border_t * (1.0f - input.border_color.a));
    }

    return etch_finalize_manual_srgb(out_pm * clip_cov, flags);
}
