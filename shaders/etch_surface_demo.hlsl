#ifdef __spirv__
[[vk::binding(0, 3)]]
#endif
cbuffer SurfaceFS : register(b0, space3)
{
    float4 viewport_time; // width, height, elapsed seconds, frame index
    float4 params[4];
};

float4 ps_main(float4 position : SV_Position, float2 uv : TEXCOORD0) : SV_Target0
{
    // params[0].w >= 0 selects a constant premultiplied color for deterministic readback.
    if (params[0].w >= 0.0f) return params[0];

    // params[0].w in (-1.5, 0) preserves the deterministic time-varying wave used by tests.
    if (params[0].w > -1.5f) {
        float wave = sin(uv.x * 5.0f + sin(uv.y * 4.0f + viewport_time.z) * 2.0f);
        float ridge = exp(-abs(uv.y - 0.5f - wave * 0.18f) * 8.0f);
        return float4(0.025f + ridge * 0.08f, 0.035f + ridge * 0.45f,
                      0.08f + ridge * 0.65f, 1.0f);
    }

    // Architectural acoustic / optical harmonic surface for Etch Showcase.
    // params[1].x = light_mode (0 dark, 1 light), params[1].y = view phase offset.
    float light = saturate(params[1].x);
    float phase = params[1].y * 0.85f + viewport_time.z * 0.35f;

    float aspect = max(viewport_time.x, 1.0f) / max(viewport_time.y, 1.0f);
    float2 p = float2((uv.x - 0.5f) * aspect, uv.y - 0.5f);

    // Smooth coupled standing-wave potential field (linear optical caustics).
    float f1 = sin(p.x * 3.1f + phase * 0.7f + sin(p.y * 2.8f - phase * 0.4f) * 0.85f);
    float f2 = cos(p.x * 1.9f - p.y * 3.6f + phase * 0.5f);
    float f3 = sin((p.x * 0.65f + p.y * 1.15f) * 5.2f - phase * 0.3f);
    float field = 0.52f * f1 + 0.33f * f2 + 0.15f * f3;

    // Soft silk caustics + fine architectural topographic contour lines.
    float ridge_primary = exp(-abs(uv.y - 0.50f - field * 0.19f) * 7.5f);
    float ridge_secondary = exp(-abs(uv.y - 0.54f + f2 * 0.14f - f1 * 0.08f) * 11.0f);
    float contour_raw = abs(frac(field * 3.2f + 0.5f) - 0.5f);
    float contour = exp(-contour_raw * 34.0f) * (0.28f + 0.72f * ridge_primary);

    // Subtle precision coordinate reticle (very low contrast).
    float2 g = abs(frac(uv * float2(16.0f, 8.0f) + 0.5f) - 0.5f);
    float grid_x = smoothstep(0.025f, 0.0f, g.x);
    float grid_y = smoothstep(0.025f, 0.0f, g.y);
    float reticle = max(grid_x, grid_y) * 0.018f;

    // Gentle directional studio vignette.
    float radial = dot(p * float2(0.58f, 1.05f), p * float2(0.58f, 1.05f));
    float vig = saturate(1.0f - radial * 0.42f);

    // Dark theme: matte obsidian carbon + brushed titanium-silver & muted slate-cobalt mist.
    float3 dark_base = float3(0.0052f, 0.0054f, 0.0062f) * (0.72f + 0.28f * vig);
    float3 dark_silk = float3(0.036f, 0.044f, 0.068f) * ridge_primary
                     + float3(0.028f, 0.026f, 0.024f) * ridge_secondary;
    float3 dark_line = float3(0.115f, 0.130f, 0.175f) * contour * 0.58f
                     + float3(0.024f, 0.026f, 0.032f) * reticle;
    float3 dark_col = dark_base + (dark_silk + dark_line) * (0.65f + 0.35f * vig);

    // Light theme: architectural alabaster stone + cool pewter mist & crisp slate contours.
    float3 light_base = float3(0.765f, 0.772f, 0.790f) * (0.93f + 0.07f * vig);
    float3 light_mist = float3(-0.215f, -0.190f, -0.135f) * ridge_primary * 0.90f
                      + float3(0.095f, 0.096f, 0.100f) * ridge_secondary * 0.72f;
    float3 light_line = float3(-0.295f, -0.270f, -0.220f) * contour * 0.56f
                      - float3(0.036f, 0.036f, 0.040f) * reticle;
    float3 light_col = saturate(light_base + light_mist + light_line);

    return float4(lerp(dark_col, light_col, light), 1.0f);
}
