// HLSL source SHA-256 656131a7ff1a10a08a83d9b832c899eb8036b23a5ac763a426516953a90969a5
struct ClipShapeGpu {
    bounds: vec4<f32>,
    radii: vec4<f32>,
    meta_: vec4<u32>,
    mask_params: vec4<f32>,
}

struct typeStructuredBufferClipShapeGpu {
    member: array<ClipShapeGpu>,
}

struct typeStructuredBufferv4uint {
    member: array<vec4<u32>>,
}

struct typeStructuredBufferv2uint {
    member: array<vec2<u32>>,
}

@group(2) @binding(0)
var g_mask_tex: texture_2d<f32>;
@group(2) @binding(1)
var g_mask_smp: sampler;
@group(2) @binding(2)
var<storage> g_clip_shapes: typeStructuredBufferClipShapeGpu;
@group(2) @binding(3)
var<storage> g_slug_curves: typeStructuredBufferv4uint;
@group(2) @binding(4)
var<storage> g_slug_bands: typeStructuredBufferv2uint;
var<private> invarTEXCOORD0_1: vec2<f32>;
var<private> invarTEXCOORD1_1: vec4<f32>;
var<private> invarTEXCOORD2_1: vec4<f32>;
var<private> invarTEXCOORD3_1: vec4<f32>;
var<private> invarTEXCOORD4_1: vec4<f32>;
var<private> invarTEXCOORD5_1: vec4<f32>;
var<private> invarTEXCOORD6_1: vec4<u32>;
var<private> invarTEXCOORD7_1: vec2<f32>;
var<private> invarTEXCOORD8_1: vec2<u32>;
var<private> outvarSV_Target0_: vec4<f32>;

fn ps_main_1() {
    var kRgss: array<vec2<f32>, 4>;
    var phi_181_: bool;
    var phi_202_: vec2<f32>;
    var phi_210_: f32;
    var phi_223_: bool;
    var phi_239_: f32;
    var phi_256_: f32;
    var phi_257_: f32;
    var phi_261_: f32;
    var phi_264_: f32;
    var phi_266_: u32;
    var phi_390_: f32;
    var phi_391_: f32;
    var phi_415_: f32;
    var phi_416_: f32;
    var phi_420_: f32;
    var phi_440_: vec2<f32>;
    var phi_448_: f32;
    var phi_461_: bool;
    var phi_477_: f32;
    var phi_494_: f32;
    var phi_500_: f32;
    var phi_571_: f32;
    var phi_583_: f32;
    var phi_593_: f32;
    var phi_605_: f32;
    var phi_262_: f32;
    var phi_265_: f32;
    var local: f32;
    var local_1: f32;
    var phi_618_: bool;
    var phi_634_: f32;
    var phi_648_: vec2<f32>;
    var phi_659_: f32;
    var phi_662_: u32;
    var phi_674_: vec2<f32>;
    var phi_688_: bool;
    var phi_713_: f32;
    var phi_716_: f32;
    var phi_718_: u32;
    var phi_890_: f32;
    var phi_891_: f32;
    var phi_892_: f32;
    var phi_919_: f32;
    var phi_920_: f32;
    var phi_933_: f32;
    var phi_934_: f32;
    var phi_714_: f32;
    var phi_717_: f32;
    var phi_944_: f32;
    var phi_947_: f32;
    var phi_949_: u32;
    var phi_1121_: f32;
    var phi_1122_: f32;
    var phi_1123_: f32;
    var phi_1150_: f32;
    var phi_1151_: f32;
    var phi_1164_: f32;
    var phi_1165_: f32;
    var phi_945_: f32;
    var phi_948_: f32;
    var local_2: f32;
    var local_3: f32;
    var local_4: f32;
    var local_5: f32;
    var local_6: f32;
    var local_7: f32;
    var local_8: f32;
    var local_9: f32;
    var phi_1178_: f32;
    var local_10: f32;
    var phi_1196_: vec4<f32>;
    var phi_1205_: vec2<f32>;
    var phi_1221_: vec4<f32>;
    var phi_1222_: bool;
    var phi_1240_: f32;
    var phi_1251_: f32;
    var phi_1262_: f32;
    var phi_1280_: f32;
    var phi_1291_: f32;
    var phi_1302_: f32;
    var phi_1305_: vec4<f32>;
    var phi_1335_: f32;
    var phi_1338_: u32;
    var phi_1350_: vec2<f32>;
    var phi_1364_: bool;
    var phi_1389_: f32;
    var phi_1392_: f32;
    var phi_1394_: u32;
    var phi_1566_: f32;
    var phi_1567_: f32;
    var phi_1568_: f32;
    var phi_1595_: f32;
    var phi_1596_: f32;
    var phi_1609_: f32;
    var phi_1610_: f32;
    var phi_1390_: f32;
    var phi_1393_: f32;
    var phi_1620_: f32;
    var phi_1623_: f32;
    var phi_1625_: u32;
    var phi_1797_: f32;
    var phi_1798_: f32;
    var phi_1799_: f32;
    var phi_1826_: f32;
    var phi_1827_: f32;
    var phi_1840_: f32;
    var phi_1841_: f32;
    var phi_1621_: f32;
    var phi_1624_: f32;
    var local_11: f32;
    var local_12: f32;
    var local_13: f32;
    var local_14: f32;
    var local_15: f32;
    var local_16: f32;
    var local_17: f32;
    var local_18: f32;
    var phi_1854_: f32;
    var local_19: f32;
    var phi_1869_: f32;
    var phi_1888_: vec4<f32>;
    var phi_1914_: f32;
    var phi_1922_: vec4<f32>;
    var phi_1930_: bool;
    var phi_1948_: f32;
    var phi_1959_: f32;
    var phi_1970_: f32;
    var phi_1974_: vec4<f32>;
    var phi_1975_: vec4<f32>;
    var local_20: f32;
    var local_21: f32;
    var local_22: u32;
    var local_23: f32;
    var local_24: f32;
    var local_25: f32;
    var local_26: f32;
    var local_27: f32;
    var local_28: f32;
    var local_29: f32;
    var local_30: f32;
    var local_31: f32;
    var local_32: f32;

    let _e103 = invarTEXCOORD0_1;
    let _e104 = invarTEXCOORD1_1;
    let _e105 = invarTEXCOORD2_1;
    let _e106 = invarTEXCOORD3_1;
    let _e107 = invarTEXCOORD4_1;
    let _e108 = invarTEXCOORD5_1;
    let _e109 = invarTEXCOORD7_1;
    switch bitcast<i32>(0u) {
        default: {
            let _e112 = invarTEXCOORD6_1[0i];
            let _e114 = invarTEXCOORD6_1[1i];
            let _e116 = invarTEXCOORD6_1[3i];
            let _e117 = bitcast<f32>(_e116);
            let _e121 = invarTEXCOORD6_1[2i];
            let _e122 = _e105.zw;
            let _e123 = _e105.xy;
            let _e126 = (max((_e122 - _e123), vec2<f32>(0f, 0f)) * 0.5f);
            let _e129 = (_e103 - ((_e123 + _e122) * 0.5f));
            phi_181_ = false;
            if ((_e114 & 4u) != 0u) {
                phi_181_ = (_e117 != 0f);
            }
            let _e132 = phi_181_;
            if _e132 {
                let _e139 = vec4(abs(_e117));
                switch bitcast<i32>(0u) {
                    default: {
                        if (_e129.x > 0f) {
                            phi_202_ = _e139.zy;
                        } else {
                            phi_202_ = _e139.wx;
                        }
                        let _e147 = phi_202_;
                        if (_e129.y > 0f) {
                            phi_210_ = _e147.x;
                        } else {
                            phi_210_ = _e147.y;
                        }
                        let _e153 = phi_210_;
                        let _e158 = max(min(_e153, min(_e126.x, _e126.y)), 0f);
                        let _e162 = ((abs(_e129) - _e126) + vec2(_e158));
                        phi_223_ = false;
                        if (_e117 < 0f) {
                            phi_223_ = (_e158 > 0f);
                        }
                        let _e165 = phi_223_;
                        if _e165 {
                            let _e166 = max(_e162, vec2<f32>(0f, 0f));
                            let _e167 = (_e166 * _e166);
                            let _e169 = sqrt(length(_e167));
                            if (_e169 > 0.0001f) {
                                phi_239_ = (length((_e167 * _e166)) / ((_e169 * _e169) * _e169));
                            } else {
                                phi_239_ = 1f;
                            }
                            let _e177 = phi_239_;
                            phi_256_ = (((min(max(_e162.x, _e162.y), 0f) + _e169) - _e158) / max(_e177, 0.0001f));
                            break;
                        }
                        phi_256_ = ((min(max(_e162.x, _e162.y), 0f) + length(max(_e162, vec2<f32>(0f, 0f)))) - _e158);
                        break;
                    }
                }
                let _e195 = phi_256_;
                phi_257_ = _e195;
            } else {
                let _e134 = (abs(_e129) - _e126);
                phi_257_ = max(_e134.x, _e134.y);
            }
            let _e197 = phi_257_;
            phi_261_ = 1f;
            phi_264_ = clamp((0.5f - _e197), 0f, 1f);
            phi_266_ = _e121;
            loop {
                let _e201 = phi_261_;
                let _e203 = phi_264_;
                let _e205 = phi_266_;
                local = _e203;
                local_1 = _e201;
                if (_e205 != 0u) {
                    let _e210 = g_clip_shapes.member[_e205].bounds;
                    let _e214 = g_clip_shapes.member[_e205].radii;
                    let _e218 = g_clip_shapes.member[_e205].meta_;
                    let _e222 = g_clip_shapes.member[_e205].mask_params;
                    let _e226 = ((_e218.y >> bitcast<u32>(1u)) & 7u);
                    let _e228 = ((_e218.y & 16u) != 0u);
                    if (_e226 == 0u) {
                        let _e367 = (_e210.zw * 0.5f);
                        let _e370 = ((_e103 - _e210.xy) - _e367);
                        switch bitcast<i32>(0u) {
                            default: {
                                if (_e370.x > 0f) {
                                    phi_440_ = _e214.zy;
                                } else {
                                    phi_440_ = _e214.wx;
                                }
                                let _e379 = phi_440_;
                                if (_e370.y > 0f) {
                                    phi_448_ = _e379.x;
                                } else {
                                    phi_448_ = _e379.y;
                                }
                                let _e385 = phi_448_;
                                let _e390 = max(min(_e385, min(_e367.x, _e367.y)), 0f);
                                let _e394 = ((abs(_e370) - _e367) + vec2(_e390));
                                phi_461_ = false;
                                if ((_e218.y & 1u) != 0u) {
                                    phi_461_ = (_e390 > 0f);
                                }
                                let _e397 = phi_461_;
                                if _e397 {
                                    let _e398 = max(_e394, vec2<f32>(0f, 0f));
                                    let _e399 = (_e398 * _e398);
                                    let _e401 = sqrt(length(_e399));
                                    if (_e401 > 0.0001f) {
                                        phi_477_ = (length((_e399 * _e398)) / ((_e401 * _e401) * _e401));
                                    } else {
                                        phi_477_ = 1f;
                                    }
                                    let _e409 = phi_477_;
                                    phi_494_ = (((min(max(_e394.x, _e394.y), 0f) + _e401) - _e390) / max(_e409, 0.0001f));
                                    break;
                                }
                                phi_494_ = ((min(max(_e394.x, _e394.y), 0f) + length(max(_e394, vec2<f32>(0f, 0f)))) - _e390);
                                break;
                            }
                        }
                        let _e427 = phi_494_;
                        let _e429 = clamp((0.5f - _e427), 0f, 1f);
                        phi_500_ = _e429;
                        if _e228 {
                            phi_500_ = (1f - _e429);
                        }
                        let _e432 = phi_500_;
                        let _e450 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e218.z & 65535u)).x), ((((_e218.z & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e218.z & 1023u) << bitcast<u32>(13u))), ((_e218.z & 32767u) > 31744u)));
                        let _e452 = (_e218.z >> bitcast<u32>(16u));
                        let _e468 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e452 & 65535u)).x), ((((_e452 & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e452 & 1023u) << bitcast<u32>(13u))), ((_e452 & 32767u) > 31744u)));
                        let _e485 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e218.w & 65535u)).x), ((((_e218.w & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e218.w & 1023u) << bitcast<u32>(13u))), ((_e218.w & 32767u) > 31744u)));
                        let _e487 = (_e218.w >> bitcast<u32>(16u));
                        let _e503 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e487 & 65535u)).x), ((((_e487 & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e487 & 1023u) << bitcast<u32>(13u))), ((_e487 & 32767u) > 31744u)));
                        phi_571_ = _e201;
                        if (_e450 > 0f) {
                            let _e506 = invarTEXCOORD0_1[1i];
                            phi_571_ = (_e201 * smoothstep(0f, _e450, (_e506 - _e210.y)));
                        }
                        let _e512 = phi_571_;
                        phi_583_ = _e512;
                        if (_e468 > 0f) {
                            let _e518 = invarTEXCOORD0_1[1i];
                            phi_583_ = (_e512 * smoothstep(0f, _e468, ((_e210.y + _e210.w) - _e518)));
                        }
                        let _e523 = phi_583_;
                        phi_593_ = _e523;
                        if (_e485 > 0f) {
                            let _e526 = invarTEXCOORD0_1[0i];
                            phi_593_ = (_e523 * smoothstep(0f, _e485, (_e526 - _e210.x)));
                        }
                        let _e532 = phi_593_;
                        phi_605_ = _e532;
                        if (_e503 > 0f) {
                            let _e538 = invarTEXCOORD0_1[0i];
                            phi_605_ = (_e532 * smoothstep(0f, _e503, ((_e210.x + _e210.z) - _e538)));
                        }
                        let _e543 = phi_605_;
                        phi_262_ = _e543;
                        phi_265_ = min(_e203, _e432);
                    } else {
                        let _e248 = (_e218.z >> bitcast<u32>(16u));
                        let _e281 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e218.w & 65535u)).x), ((((_e218.w & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e218.w & 1023u) << bitcast<u32>(13u))), ((_e218.w & 32767u) > 31744u)));
                        let _e283 = (_e218.w >> bitcast<u32>(16u));
                        let _e299 = bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e283 & 65535u)).x), ((((_e283 & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e283 & 1023u) << bitcast<u32>(13u))), ((_e283 & 32767u) > 31744u)));
                        if (_e226 == 1u) {
                            let _e342 = clamp(((dot(_e103, _e222.xy) - _e222.z) * _e222.w), 0f, 1f);
                            switch bitcast<i32>(0u) {
                                default: {
                                    let _e344 = (_e299 - _e281);
                                    if (abs(_e344) > 0.00001f) {
                                        let _e349 = clamp(((_e342 - _e281) / _e344), 0f, 1f);
                                        phi_415_ = ((_e349 * _e349) * (3f - (2f * _e349)));
                                        break;
                                    }
                                    phi_415_ = select(0f, 1f, (_e342 >= _e281));
                                    break;
                                }
                            }
                            let _e357 = phi_415_;
                            phi_416_ = _e357;
                        } else {
                            if (_e226 == 2u) {
                                let _e318 = length(((_e103 - _e222.xy) * _e222.zw));
                                switch bitcast<i32>(0u) {
                                    default: {
                                        let _e320 = (_e299 - _e281);
                                        if (abs(_e320) > 0.00001f) {
                                            let _e325 = clamp(((_e318 - _e281) / _e320), 0f, 1f);
                                            phi_390_ = ((_e325 * _e325) * (3f - (2f * _e325)));
                                            break;
                                        }
                                        phi_390_ = select(0f, 1f, (_e318 >= _e281));
                                        break;
                                    }
                                }
                                let _e333 = phi_390_;
                                phi_391_ = _e333;
                            } else {
                                let _e311 = textureSampleLevel(g_mask_tex, g_mask_smp, mix(_e222.xy, _e222.zw, clamp(((_e103 - _e210.xy) / max(_e210.zw, vec2<f32>(0.0001f, 0.0001f))), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f))), 0f);
                                phi_391_ = (1f - _e311.w);
                            }
                            let _e335 = phi_391_;
                            phi_416_ = _e335;
                        }
                        let _e359 = phi_416_;
                        phi_420_ = _e359;
                        if _e228 {
                            phi_420_ = (1f - _e359);
                        }
                        let _e362 = phi_420_;
                        phi_262_ = (_e201 * clamp(mix(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e218.z & 65535u)).x), ((((_e218.z & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e218.z & 1023u) << bitcast<u32>(13u))), ((_e218.z & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e248 & 65535u)).x), ((((_e248 & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e248 & 1023u) << bitcast<u32>(13u))), ((_e248 & 32767u) > 31744u))), _e362), 0f, 1f));
                        phi_265_ = _e203;
                    }
                    let _e545 = phi_262_;
                    let _e547 = phi_265_;
                    local_20 = _e545;
                    local_21 = _e547;
                    local_22 = _e218.x;
                    continue;
                } else {
                    break;
                }
                continuing {
                    let _e1993 = local_20;
                    phi_261_ = _e1993;
                    let _e1996 = local_21;
                    phi_264_ = _e1996;
                    let _e1999 = local_22;
                    phi_266_ = _e1999;
                }
            }
            let _e550 = local;
            let _e552 = local_1;
            let _e553 = (_e550 * _e552);
            let _e555 = max(_e104.zw, vec2<f32>(0.0001f, 0.0001f));
            let _e556 = (_e555 * 0.5f);
            let _e558 = (_e104.xy + _e556);
            let _e559 = (_e103 - _e558);
            let _e560 = (_e112 == 4u);
            phi_618_ = false;
            if _e560 {
                phi_618_ = ((_e114 & 32u) != 0u);
            }
            let _e564 = phi_618_;
            phi_634_ = _e553;
            if _e564 {
                let _e567 = (_e558.x + dot(_e109, _e559));
                let _e569 = invarTEXCOORD5_1[0i];
                let _e572 = invarTEXCOORD5_1[1i];
                phi_634_ = (_e553 * clamp((0.5f + min((_e567 - _e569), (_e572 - _e567))), 0f, 1f));
            }
            let _e579 = phi_634_;
            if (_e579 <= 0f) {
                phi_1975_ = vec4<f32>(0f, 0f, 0f, 0f);
                break;
            }
            kRgss = array<vec2<f32>, 4>(vec2<f32>(-0.125f, -0.375f), vec2<f32>(0.375f, -0.125f), vec2<f32>(0.125f, 0.375f), vec2<f32>(-0.375f, 0.125f));
            let _e584 = (min(_e555.x, _e555.y) < 42f);
            let _e585 = select(1u, 4u, _e584);
            let _e586 = (vec2<f32>(1f, 1f) / _e555);
            if _e584 {
                phi_648_ = (_e555 * 2f);
            } else {
                phi_648_ = _e555;
            }
            let _e589 = phi_648_;
            if _e560 {
                let _e1281 = invarTEXCOORD7_1[0i];
                let _e1285 = invarTEXCOORD7_1[1i];
                let _e1288 = ((_e1281 * _e559.x) + (_e1285 * _e559.y));
                let _e1292 = ((-(_e1285) * _e559.x) + (_e1281 * _e559.y));
                let _e1300 = vec2<f32>(((_e1288 + _e556.x) / _e555.x), (1f - ((_e1292 + _e556.y) / _e555.y)));
                phi_1335_ = 0f;
                phi_1338_ = 0u;
                loop {
                    let _e1302 = phi_1335_;
                    let _e1304 = phi_1338_;
                    local_19 = _e1302;
                    if (_e1304 < _e585) {
                        if _e584 {
                            let _e1307 = kRgss[_e1304];
                            phi_1350_ = (_e1300 + (_e1307 * _e586));
                        } else {
                            phi_1350_ = _e1300;
                        }
                        let _e1311 = phi_1350_;
                        let _e1313 = invarTEXCOORD8_1[0i];
                        let _e1315 = invarTEXCOORD8_1[1i];
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e1317 = (_e1315 & 65535u);
                                let _e1320 = ((_e1315 >> bitcast<u32>(16u)) & 65535u);
                                phi_1364_ = true;
                                if (_e1317 != 0u) {
                                    phi_1364_ = (_e1320 == 0u);
                                }
                                let _e1324 = phi_1364_;
                                if _e1324 {
                                    phi_1854_ = 0f;
                                    break;
                                }
                                let _e1344 = g_slug_bands.member[((_e1313 + bitcast<u32>(clamp(i32((_e1311.y * f32(_e1317))), 0i, (bitcast<i32>(_e1317) - 1i)))) * 2u)];
                                phi_1389_ = 0f;
                                phi_1392_ = 0f;
                                phi_1394_ = 0u;
                                loop {
                                    let _e1348 = phi_1389_;
                                    let _e1350 = phi_1392_;
                                    let _e1352 = phi_1394_;
                                    local_11 = _e1350;
                                    local_12 = _e1348;
                                    local_15 = _e1348;
                                    local_17 = _e1350;
                                    if (_e1352 < _e1344.x) {
                                        let _e1360 = g_slug_bands.member[(((_e1313 + _e1344.y) + _e1352) * 2u)][0i];
                                        let _e1363 = g_slug_curves.member[_e1360];
                                        let _e1382 = (_e1363.x >> bitcast<u32>(16u));
                                        let _e1400 = (vec2<f32>(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e1363.x & 65535u)).x), ((((_e1363.x & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e1363.x & 1023u) << bitcast<u32>(13u))), ((_e1363.x & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e1382 & 65535u)).x), ((((_e1382 & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e1382 & 1023u) << bitcast<u32>(13u))), ((_e1382 & 32767u) > 31744u)))) - _e1311);
                                        let _e1419 = (_e1363.y >> bitcast<u32>(16u));
                                        let _e1437 = (vec2<f32>(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e1363.y & 65535u)).x), ((((_e1363.y & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e1363.y & 1023u) << bitcast<u32>(13u))), ((_e1363.y & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e1419 & 65535u)).x), ((((_e1419 & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e1419 & 1023u) << bitcast<u32>(13u))), ((_e1419 & 32767u) > 31744u)))) - _e1311);
                                        let _e1456 = (_e1363.z >> bitcast<u32>(16u));
                                        let _e1474 = (vec2<f32>(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e1363.z & 65535u)).x), ((((_e1363.z & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e1363.z & 1023u) << bitcast<u32>(13u))), ((_e1363.z & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e1456 & 65535u)).x), ((((_e1456 & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e1456 & 1023u) << bitcast<u32>(13u))), ((_e1456 & 32767u) > 31744u)))) - _e1311);
                                        if ((max(max(_e1400.x, _e1437.x), _e1474.x) * _e589.x) < -0.5f) {
                                            break;
                                        }
                                        let _e1503 = (11892u >> bitcast<u32>(((((bitcast<u32>(_e1474.y) >> bitcast<u32>(29u)) & 4u) | ((((bitcast<u32>(_e1437.y) >> bitcast<u32>(30u)) & 2u) | ((bitcast<u32>(_e1400.y) >> bitcast<u32>(31u)) & 4294967293u)) & 4294967291u)) & 31u)));
                                        let _e1504 = (_e1503 & 257u);
                                        phi_1390_ = _e1348;
                                        phi_1393_ = _e1350;
                                        if (_e1504 != 0u) {
                                            let _e1506 = vec4<f32>(_e1400.x, _e1400.y, _e1437.x, _e1437.y);
                                            let _e1507 = _e1506.xy;
                                            let _e1508 = _e1506.zw;
                                            let _e1511 = ((_e1507 - (_e1508 * 2f)) + _e1474);
                                            let _e1512 = (_e1507 - _e1508);
                                            if (abs(_e1511.y) < 0.000015258789f) {
                                                if (abs(_e1512.y) > 0.000001f) {
                                                    phi_1566_ = clamp((_e1400.y * (0.5f / _e1512.y)), -10000f, 10000f);
                                                } else {
                                                    phi_1566_ = 0.5f;
                                                }
                                                let _e1534 = phi_1566_;
                                                phi_1567_ = _e1534;
                                                phi_1568_ = _e1534;
                                            } else {
                                                let _e1516 = (1f / _e1511.y);
                                                let _e1522 = sqrt(max(((_e1512.y * _e1512.y) - (_e1511.y * _e1400.y)), 0f));
                                                phi_1567_ = ((_e1512.y + _e1522) * _e1516);
                                                phi_1568_ = ((_e1512.y - _e1522) * _e1516);
                                            }
                                            let _e1536 = phi_1567_;
                                            let _e1538 = phi_1568_;
                                            let _e1542 = (_e1512.x * 2f);
                                            let _e1551 = (vec2<f32>(((((_e1511.x * _e1538) - _e1542) * _e1538) + _e1400.x), ((((_e1511.x * _e1536) - _e1542) * _e1536) + _e1400.x)) * _e589.x);
                                            phi_1595_ = _e1348;
                                            phi_1596_ = _e1350;
                                            if ((_e1503 & 1u) != 0u) {
                                                phi_1595_ = max(_e1348, clamp((1f - (abs(_e1551.x) * 2f)), 0f, 1f));
                                                phi_1596_ = (_e1350 + clamp((_e1551.x + 0.5f), 0f, 1f));
                                            }
                                            let _e1564 = phi_1595_;
                                            let _e1566 = phi_1596_;
                                            phi_1609_ = _e1564;
                                            phi_1610_ = _e1566;
                                            if (_e1504 > 1u) {
                                                phi_1609_ = max(_e1564, clamp((1f - (abs(_e1551.y) * 2f)), 0f, 1f));
                                                phi_1610_ = (_e1566 - clamp((_e1551.y + 0.5f), 0f, 1f));
                                            }
                                            let _e1578 = phi_1609_;
                                            let _e1580 = phi_1610_;
                                            phi_1390_ = _e1578;
                                            phi_1393_ = _e1580;
                                        }
                                        let _e1582 = phi_1390_;
                                        let _e1584 = phi_1393_;
                                        local_29 = _e1582;
                                        local_30 = _e1584;
                                        continue;
                                    } else {
                                        break;
                                    }
                                    continuing {
                                        let _e2089 = local_29;
                                        phi_1389_ = _e2089;
                                        let _e2092 = local_30;
                                        phi_1392_ = _e2092;
                                        phi_1394_ = (_e1352 + 1u);
                                    }
                                }
                                let _e1592 = g_slug_bands.member[(((_e1313 + _e1317) + bitcast<u32>(clamp(i32((_e1311.x * f32(_e1320))), 0i, (bitcast<i32>(_e1320) - 1i)))) * 2u)];
                                phi_1620_ = 0f;
                                phi_1623_ = 0f;
                                phi_1625_ = 0u;
                                loop {
                                    let _e1596 = phi_1620_;
                                    let _e1598 = phi_1623_;
                                    let _e1600 = phi_1625_;
                                    local_13 = _e1598;
                                    local_14 = _e1596;
                                    local_16 = _e1596;
                                    local_18 = _e1598;
                                    if (_e1600 < _e1592.x) {
                                        let _e1608 = g_slug_bands.member[(((_e1313 + _e1592.y) + _e1600) * 2u)][0i];
                                        let _e1611 = g_slug_curves.member[_e1608];
                                        let _e1630 = (_e1611.x >> bitcast<u32>(16u));
                                        let _e1648 = (vec2<f32>(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e1611.x & 65535u)).x), ((((_e1611.x & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e1611.x & 1023u) << bitcast<u32>(13u))), ((_e1611.x & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e1630 & 65535u)).x), ((((_e1630 & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e1630 & 1023u) << bitcast<u32>(13u))), ((_e1630 & 32767u) > 31744u)))) - _e1311);
                                        let _e1667 = (_e1611.y >> bitcast<u32>(16u));
                                        let _e1685 = (vec2<f32>(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e1611.y & 65535u)).x), ((((_e1611.y & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e1611.y & 1023u) << bitcast<u32>(13u))), ((_e1611.y & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e1667 & 65535u)).x), ((((_e1667 & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e1667 & 1023u) << bitcast<u32>(13u))), ((_e1667 & 32767u) > 31744u)))) - _e1311);
                                        let _e1704 = (_e1611.z >> bitcast<u32>(16u));
                                        let _e1722 = (vec2<f32>(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e1611.z & 65535u)).x), ((((_e1611.z & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e1611.z & 1023u) << bitcast<u32>(13u))), ((_e1611.z & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e1704 & 65535u)).x), ((((_e1704 & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e1704 & 1023u) << bitcast<u32>(13u))), ((_e1704 & 32767u) > 31744u)))) - _e1311);
                                        if ((max(max(_e1648.y, _e1685.y), _e1722.y) * _e589.y) < -0.5f) {
                                            break;
                                        }
                                        let _e1751 = (11892u >> bitcast<u32>(((((bitcast<u32>(_e1722.x) >> bitcast<u32>(29u)) & 4u) | ((((bitcast<u32>(_e1685.x) >> bitcast<u32>(30u)) & 2u) | ((bitcast<u32>(_e1648.x) >> bitcast<u32>(31u)) & 4294967293u)) & 4294967291u)) & 31u)));
                                        let _e1752 = (_e1751 & 257u);
                                        phi_1621_ = _e1596;
                                        phi_1624_ = _e1598;
                                        if (_e1752 != 0u) {
                                            let _e1754 = vec4<f32>(_e1648.x, _e1648.y, _e1685.x, _e1685.y);
                                            let _e1755 = _e1754.xy;
                                            let _e1756 = _e1754.zw;
                                            let _e1759 = ((_e1755 - (_e1756 * 2f)) + _e1722);
                                            let _e1760 = (_e1755 - _e1756);
                                            if (abs(_e1759.x) < 0.000015258789f) {
                                                if (abs(_e1760.x) > 0.000001f) {
                                                    phi_1797_ = clamp((_e1648.x * (0.5f / _e1760.x)), -10000f, 10000f);
                                                } else {
                                                    phi_1797_ = 0.5f;
                                                }
                                                let _e1782 = phi_1797_;
                                                phi_1798_ = _e1782;
                                                phi_1799_ = _e1782;
                                            } else {
                                                let _e1764 = (1f / _e1759.x);
                                                let _e1770 = sqrt(max(((_e1760.x * _e1760.x) - (_e1759.x * _e1648.x)), 0f));
                                                phi_1798_ = ((_e1760.x + _e1770) * _e1764);
                                                phi_1799_ = ((_e1760.x - _e1770) * _e1764);
                                            }
                                            let _e1784 = phi_1798_;
                                            let _e1786 = phi_1799_;
                                            let _e1790 = (_e1760.y * 2f);
                                            let _e1799 = (vec2<f32>(((((_e1759.y * _e1786) - _e1790) * _e1786) + _e1648.y), ((((_e1759.y * _e1784) - _e1790) * _e1784) + _e1648.y)) * _e589.y);
                                            phi_1826_ = _e1596;
                                            phi_1827_ = _e1598;
                                            if ((_e1751 & 1u) != 0u) {
                                                phi_1826_ = max(_e1596, clamp((1f - (abs(_e1799.x) * 2f)), 0f, 1f));
                                                phi_1827_ = (_e1598 - clamp((_e1799.x + 0.5f), 0f, 1f));
                                            }
                                            let _e1812 = phi_1826_;
                                            let _e1814 = phi_1827_;
                                            phi_1840_ = _e1812;
                                            phi_1841_ = _e1814;
                                            if (_e1752 > 1u) {
                                                phi_1840_ = max(_e1812, clamp((1f - (abs(_e1799.y) * 2f)), 0f, 1f));
                                                phi_1841_ = (_e1814 + clamp((_e1799.y + 0.5f), 0f, 1f));
                                            }
                                            let _e1826 = phi_1840_;
                                            let _e1828 = phi_1841_;
                                            phi_1621_ = _e1826;
                                            phi_1624_ = _e1828;
                                        }
                                        let _e1830 = phi_1621_;
                                        let _e1832 = phi_1624_;
                                        local_31 = _e1830;
                                        local_32 = _e1832;
                                        continue;
                                    } else {
                                        break;
                                    }
                                    continuing {
                                        let _e2105 = local_31;
                                        phi_1620_ = _e2105;
                                        let _e2108 = local_32;
                                        phi_1623_ = _e2108;
                                        phi_1625_ = (_e1600 + 1u);
                                    }
                                }
                                let _e1835 = local_11;
                                let _e1837 = local_12;
                                let _e1840 = local_13;
                                let _e1842 = local_14;
                                let _e1847 = local_15;
                                let _e1849 = local_16;
                                let _e1854 = local_17;
                                let _e1857 = local_18;
                                phi_1854_ = clamp(max((abs(((_e1835 * _e1837) + (_e1840 * _e1842))) / max((_e1847 + _e1849), 0.000015258789f)), min(abs(_e1854), abs(_e1857))), 0f, 1f);
                                break;
                            }
                        }
                        let _e1863 = phi_1854_;
                        local_28 = (_e1302 + _e1863);
                        continue;
                    } else {
                        break;
                    }
                    continuing {
                        let _e2083 = local_28;
                        phi_1335_ = _e2083;
                        phi_1338_ = (_e1304 + 1u);
                    }
                }
                let _e1868 = local_19;
                let _e1869 = (_e1868 * select(1f, 0.25f, _e584));
                phi_1869_ = _e1869;
                if any((_e109 != vec2<f32>(1f, 0f))) {
                    phi_1869_ = (_e1869 * clamp((0.5f - max((abs(_e1288) - _e556.x), (abs(_e1292) - _e556.y))), 0f, 1f));
                }
                let _e1881 = phi_1869_;
                phi_1888_ = _e106;
                if ((_e114 & 33u) == 1u) {
                    let _e1885 = invarTEXCOORD0_1[0i];
                    let _e1887 = invarTEXCOORD1_1[0i];
                    let _e1890 = invarTEXCOORD5_1[0i];
                    let _e1892 = invarTEXCOORD5_1[1i];
                    phi_1888_ = mix(_e106, _e107, vec4(smoothstep(_e1890, max(_e1892, (_e1890 + 0.5f)), (_e1885 - _e1887))));
                }
                let _e1899 = phi_1888_;
                phi_1914_ = _e1881;
                if ((_e114 & 16u) != 0u) {
                    let _e1904 = clamp(((28f - _e555.y) * 0.0625f), 0f, 1f);
                    let _e1909 = (2f * pow(clamp(dot(_e1899.xyz, vec3<f32>(0.2126f, 0.7152f, 0.0722f)), 0f, 1f), 0.45454544f));
                    let _e1920 = mix(_e1881, (_e1881 * (2f - _e1881)), ((clamp((1f - _e1909), 0f, 1f) * 0.24f) * _e1904));
                    phi_1914_ = mix(_e1920, (_e1920 * _e1920), ((clamp((_e1909 - 1f), 0f, 1f) * 0.14f) * _e1904));
                }
                let _e1924 = phi_1914_;
                phi_1922_ = (vec4<f32>(_e1899.x, _e1899.y, _e1899.z, 1f) * (_e1899.w * _e1924));
            } else {
                let _e591 = ((_e559 + _e556) / _e555);
                let _e595 = vec2<f32>(_e591.x, (1f - _e591.y));
                phi_659_ = 0f;
                phi_662_ = 0u;
                loop {
                    let _e597 = phi_659_;
                    let _e599 = phi_662_;
                    local_10 = _e597;
                    if (_e599 < _e585) {
                        if _e584 {
                            let _e602 = kRgss[_e599];
                            phi_674_ = (_e595 + (_e602 * _e586));
                        } else {
                            phi_674_ = _e595;
                        }
                        let _e606 = phi_674_;
                        let _e608 = invarTEXCOORD8_1[0i];
                        let _e610 = invarTEXCOORD8_1[1i];
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e612 = (_e610 & 65535u);
                                let _e615 = ((_e610 >> bitcast<u32>(16u)) & 65535u);
                                phi_688_ = true;
                                if (_e612 != 0u) {
                                    phi_688_ = (_e615 == 0u);
                                }
                                let _e619 = phi_688_;
                                if _e619 {
                                    phi_1178_ = 0f;
                                    break;
                                }
                                let _e639 = g_slug_bands.member[((_e608 + bitcast<u32>(clamp(i32((_e606.y * f32(_e612))), 0i, (bitcast<i32>(_e612) - 1i)))) * 2u)];
                                phi_713_ = 0f;
                                phi_716_ = 0f;
                                phi_718_ = 0u;
                                loop {
                                    let _e643 = phi_713_;
                                    let _e645 = phi_716_;
                                    let _e647 = phi_718_;
                                    local_2 = _e645;
                                    local_3 = _e643;
                                    local_6 = _e643;
                                    local_8 = _e645;
                                    if (_e647 < _e639.x) {
                                        let _e655 = g_slug_bands.member[(((_e608 + _e639.y) + _e647) * 2u)][0i];
                                        let _e658 = g_slug_curves.member[_e655];
                                        let _e677 = (_e658.x >> bitcast<u32>(16u));
                                        let _e695 = (vec2<f32>(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e658.x & 65535u)).x), ((((_e658.x & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e658.x & 1023u) << bitcast<u32>(13u))), ((_e658.x & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e677 & 65535u)).x), ((((_e677 & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e677 & 1023u) << bitcast<u32>(13u))), ((_e677 & 32767u) > 31744u)))) - _e606);
                                        let _e714 = (_e658.y >> bitcast<u32>(16u));
                                        let _e732 = (vec2<f32>(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e658.y & 65535u)).x), ((((_e658.y & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e658.y & 1023u) << bitcast<u32>(13u))), ((_e658.y & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e714 & 65535u)).x), ((((_e714 & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e714 & 1023u) << bitcast<u32>(13u))), ((_e714 & 32767u) > 31744u)))) - _e606);
                                        let _e751 = (_e658.z >> bitcast<u32>(16u));
                                        let _e769 = (vec2<f32>(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e658.z & 65535u)).x), ((((_e658.z & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e658.z & 1023u) << bitcast<u32>(13u))), ((_e658.z & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e751 & 65535u)).x), ((((_e751 & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e751 & 1023u) << bitcast<u32>(13u))), ((_e751 & 32767u) > 31744u)))) - _e606);
                                        if ((max(max(_e695.x, _e732.x), _e769.x) * _e589.x) < -0.5f) {
                                            break;
                                        }
                                        let _e798 = (11892u >> bitcast<u32>(((((bitcast<u32>(_e769.y) >> bitcast<u32>(29u)) & 4u) | ((((bitcast<u32>(_e732.y) >> bitcast<u32>(30u)) & 2u) | ((bitcast<u32>(_e695.y) >> bitcast<u32>(31u)) & 4294967293u)) & 4294967291u)) & 31u)));
                                        let _e799 = (_e798 & 257u);
                                        phi_714_ = _e643;
                                        phi_717_ = _e645;
                                        if (_e799 != 0u) {
                                            let _e801 = vec4<f32>(_e695.x, _e695.y, _e732.x, _e732.y);
                                            let _e802 = _e801.xy;
                                            let _e803 = _e801.zw;
                                            let _e806 = ((_e802 - (_e803 * 2f)) + _e769);
                                            let _e807 = (_e802 - _e803);
                                            if (abs(_e806.y) < 0.000015258789f) {
                                                if (abs(_e807.y) > 0.000001f) {
                                                    phi_890_ = clamp((_e695.y * (0.5f / _e807.y)), -10000f, 10000f);
                                                } else {
                                                    phi_890_ = 0.5f;
                                                }
                                                let _e829 = phi_890_;
                                                phi_891_ = _e829;
                                                phi_892_ = _e829;
                                            } else {
                                                let _e811 = (1f / _e806.y);
                                                let _e817 = sqrt(max(((_e807.y * _e807.y) - (_e806.y * _e695.y)), 0f));
                                                phi_891_ = ((_e807.y + _e817) * _e811);
                                                phi_892_ = ((_e807.y - _e817) * _e811);
                                            }
                                            let _e831 = phi_891_;
                                            let _e833 = phi_892_;
                                            let _e837 = (_e807.x * 2f);
                                            let _e846 = (vec2<f32>(((((_e806.x * _e833) - _e837) * _e833) + _e695.x), ((((_e806.x * _e831) - _e837) * _e831) + _e695.x)) * _e589.x);
                                            phi_919_ = _e643;
                                            phi_920_ = _e645;
                                            if ((_e798 & 1u) != 0u) {
                                                phi_919_ = max(_e643, clamp((1f - (abs(_e846.x) * 2f)), 0f, 1f));
                                                phi_920_ = (_e645 + clamp((_e846.x + 0.5f), 0f, 1f));
                                            }
                                            let _e859 = phi_919_;
                                            let _e861 = phi_920_;
                                            phi_933_ = _e859;
                                            phi_934_ = _e861;
                                            if (_e799 > 1u) {
                                                phi_933_ = max(_e859, clamp((1f - (abs(_e846.y) * 2f)), 0f, 1f));
                                                phi_934_ = (_e861 - clamp((_e846.y + 0.5f), 0f, 1f));
                                            }
                                            let _e873 = phi_933_;
                                            let _e875 = phi_934_;
                                            phi_714_ = _e873;
                                            phi_717_ = _e875;
                                        }
                                        let _e877 = phi_714_;
                                        let _e879 = phi_717_;
                                        local_24 = _e877;
                                        local_25 = _e879;
                                        continue;
                                    } else {
                                        break;
                                    }
                                    continuing {
                                        let _e2030 = local_24;
                                        phi_713_ = _e2030;
                                        let _e2033 = local_25;
                                        phi_716_ = _e2033;
                                        phi_718_ = (_e647 + 1u);
                                    }
                                }
                                let _e887 = g_slug_bands.member[(((_e608 + _e612) + bitcast<u32>(clamp(i32((_e606.x * f32(_e615))), 0i, (bitcast<i32>(_e615) - 1i)))) * 2u)];
                                phi_944_ = 0f;
                                phi_947_ = 0f;
                                phi_949_ = 0u;
                                loop {
                                    let _e891 = phi_944_;
                                    let _e893 = phi_947_;
                                    let _e895 = phi_949_;
                                    local_4 = _e893;
                                    local_5 = _e891;
                                    local_7 = _e891;
                                    local_9 = _e893;
                                    if (_e895 < _e887.x) {
                                        let _e903 = g_slug_bands.member[(((_e608 + _e887.y) + _e895) * 2u)][0i];
                                        let _e906 = g_slug_curves.member[_e903];
                                        let _e925 = (_e906.x >> bitcast<u32>(16u));
                                        let _e943 = (vec2<f32>(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e906.x & 65535u)).x), ((((_e906.x & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e906.x & 1023u) << bitcast<u32>(13u))), ((_e906.x & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e925 & 65535u)).x), ((((_e925 & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e925 & 1023u) << bitcast<u32>(13u))), ((_e925 & 32767u) > 31744u)))) - _e606);
                                        let _e962 = (_e906.y >> bitcast<u32>(16u));
                                        let _e980 = (vec2<f32>(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e906.y & 65535u)).x), ((((_e906.y & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e906.y & 1023u) << bitcast<u32>(13u))), ((_e906.y & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e962 & 65535u)).x), ((((_e962 & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e962 & 1023u) << bitcast<u32>(13u))), ((_e962 & 32767u) > 31744u)))) - _e606);
                                        let _e999 = (_e906.z >> bitcast<u32>(16u));
                                        let _e1017 = (vec2<f32>(bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e906.z & 65535u)).x), ((((_e906.z & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e906.z & 1023u) << bitcast<u32>(13u))), ((_e906.z & 32767u) > 31744u))), bitcast<f32>(select(bitcast<u32>(unpack2x16float((_e999 & 65535u)).x), ((((_e999 & 32768u) << bitcast<u32>(16u)) | 2139095040u) | ((_e999 & 1023u) << bitcast<u32>(13u))), ((_e999 & 32767u) > 31744u)))) - _e606);
                                        if ((max(max(_e943.y, _e980.y), _e1017.y) * _e589.y) < -0.5f) {
                                            break;
                                        }
                                        let _e1046 = (11892u >> bitcast<u32>(((((bitcast<u32>(_e1017.x) >> bitcast<u32>(29u)) & 4u) | ((((bitcast<u32>(_e980.x) >> bitcast<u32>(30u)) & 2u) | ((bitcast<u32>(_e943.x) >> bitcast<u32>(31u)) & 4294967293u)) & 4294967291u)) & 31u)));
                                        let _e1047 = (_e1046 & 257u);
                                        phi_945_ = _e891;
                                        phi_948_ = _e893;
                                        if (_e1047 != 0u) {
                                            let _e1049 = vec4<f32>(_e943.x, _e943.y, _e980.x, _e980.y);
                                            let _e1050 = _e1049.xy;
                                            let _e1051 = _e1049.zw;
                                            let _e1054 = ((_e1050 - (_e1051 * 2f)) + _e1017);
                                            let _e1055 = (_e1050 - _e1051);
                                            if (abs(_e1054.x) < 0.000015258789f) {
                                                if (abs(_e1055.x) > 0.000001f) {
                                                    phi_1121_ = clamp((_e943.x * (0.5f / _e1055.x)), -10000f, 10000f);
                                                } else {
                                                    phi_1121_ = 0.5f;
                                                }
                                                let _e1077 = phi_1121_;
                                                phi_1122_ = _e1077;
                                                phi_1123_ = _e1077;
                                            } else {
                                                let _e1059 = (1f / _e1054.x);
                                                let _e1065 = sqrt(max(((_e1055.x * _e1055.x) - (_e1054.x * _e943.x)), 0f));
                                                phi_1122_ = ((_e1055.x + _e1065) * _e1059);
                                                phi_1123_ = ((_e1055.x - _e1065) * _e1059);
                                            }
                                            let _e1079 = phi_1122_;
                                            let _e1081 = phi_1123_;
                                            let _e1085 = (_e1055.y * 2f);
                                            let _e1094 = (vec2<f32>(((((_e1054.y * _e1081) - _e1085) * _e1081) + _e943.y), ((((_e1054.y * _e1079) - _e1085) * _e1079) + _e943.y)) * _e589.y);
                                            phi_1150_ = _e891;
                                            phi_1151_ = _e893;
                                            if ((_e1046 & 1u) != 0u) {
                                                phi_1150_ = max(_e891, clamp((1f - (abs(_e1094.x) * 2f)), 0f, 1f));
                                                phi_1151_ = (_e893 - clamp((_e1094.x + 0.5f), 0f, 1f));
                                            }
                                            let _e1107 = phi_1150_;
                                            let _e1109 = phi_1151_;
                                            phi_1164_ = _e1107;
                                            phi_1165_ = _e1109;
                                            if (_e1047 > 1u) {
                                                phi_1164_ = max(_e1107, clamp((1f - (abs(_e1094.y) * 2f)), 0f, 1f));
                                                phi_1165_ = (_e1109 + clamp((_e1094.y + 0.5f), 0f, 1f));
                                            }
                                            let _e1121 = phi_1164_;
                                            let _e1123 = phi_1165_;
                                            phi_945_ = _e1121;
                                            phi_948_ = _e1123;
                                        }
                                        let _e1125 = phi_945_;
                                        let _e1127 = phi_948_;
                                        local_26 = _e1125;
                                        local_27 = _e1127;
                                        continue;
                                    } else {
                                        break;
                                    }
                                    continuing {
                                        let _e2046 = local_26;
                                        phi_944_ = _e2046;
                                        let _e2049 = local_27;
                                        phi_947_ = _e2049;
                                        phi_949_ = (_e895 + 1u);
                                    }
                                }
                                let _e1130 = local_2;
                                let _e1132 = local_3;
                                let _e1135 = local_4;
                                let _e1137 = local_5;
                                let _e1142 = local_6;
                                let _e1144 = local_7;
                                let _e1149 = local_8;
                                let _e1152 = local_9;
                                phi_1178_ = clamp(max((abs(((_e1130 * _e1132) + (_e1135 * _e1137))) / max((_e1142 + _e1144), 0.000015258789f)), min(abs(_e1149), abs(_e1152))), 0f, 1f);
                                break;
                            }
                        }
                        let _e1158 = phi_1178_;
                        local_23 = (_e597 + _e1158);
                        continue;
                    } else {
                        break;
                    }
                    continuing {
                        let _e2024 = local_23;
                        phi_659_ = _e2024;
                        phi_662_ = (_e599 + 1u);
                    }
                }
                let _e1163 = local_10;
                if ((_e114 & 1u) != 0u) {
                    let _e1177 = _e108.xy;
                    let _e1178 = length(_e1177);
                    if (_e1178 > 0.0001f) {
                        phi_1205_ = (_e1177 / vec2(_e1178));
                    } else {
                        phi_1205_ = vec2<f32>(0f, 1f);
                    }
                    let _e1183 = phi_1205_;
                    phi_1221_ = mix(_e106, _e107, vec4(clamp((0.5f + (dot((_e591 - vec2<f32>(0.5f, 0.5f)), _e1183) / (2f * max((0.5f * (abs(_e1183.x) + abs(_e1183.y))), 0.0001f)))), 0f, 1f)));
                    phi_1222_ = true;
                } else {
                    let _e1168 = ((_e114 & 2u) != 0u);
                    phi_1196_ = _e106;
                    if _e1168 {
                        phi_1196_ = mix(_e106, _e107, vec4(clamp(length(((_e591 - vec2<f32>(0.5f, 0.5f)) * 2f)), 0f, 1f)));
                    }
                    let _e1176 = phi_1196_;
                    phi_1221_ = _e1176;
                    phi_1222_ = _e1168;
                }
                let _e1200 = phi_1221_;
                let _e1202 = phi_1222_;
                phi_1305_ = _e1200;
                if _e1202 {
                    let _e1207 = clamp(_e1200, vec4<f32>(0f, 0f, 0f, 0f), vec4<f32>(1f, 1f, 1f, 1f));
                    if (_e1207.x <= 0.0031308f) {
                        phi_1240_ = (_e1207.x * 12.92f);
                    } else {
                        phi_1240_ = ((1.055f * pow(max(_e1207.x, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e1216 = phi_1240_;
                    if (_e1207.y <= 0.0031308f) {
                        phi_1251_ = (_e1207.y * 12.92f);
                    } else {
                        phi_1251_ = ((1.055f * pow(max(_e1207.y, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e1225 = phi_1251_;
                    if (_e1207.z <= 0.0031308f) {
                        phi_1262_ = (_e1207.z * 12.92f);
                    } else {
                        phi_1262_ = ((1.055f * pow(max(_e1207.z, 0f), 0.41666666f)) - 0.055f);
                    }
                    let _e1234 = phi_1262_;
                    let _e1241 = clamp((vec4<f32>(_e1216, _e1225, _e1234, f32()).xyz + vec3(((fract((52.982918f * fract(dot(_e103, vec2<f32>(0.06711056f, 0.00583715f))))) - 0.5f) * 0.003921569f))), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                    if (_e1241.x <= 0.04045f) {
                        phi_1280_ = (_e1241.x * 0.07739938f);
                    } else {
                        phi_1280_ = pow(max(((_e1241.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e1250 = phi_1280_;
                    if (_e1241.y <= 0.04045f) {
                        phi_1291_ = (_e1241.y * 0.07739938f);
                    } else {
                        phi_1291_ = pow(max(((_e1241.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e1259 = phi_1291_;
                    if (_e1241.z <= 0.04045f) {
                        phi_1302_ = (_e1241.z * 0.07739938f);
                    } else {
                        phi_1302_ = pow(max(((_e1241.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e1268 = phi_1302_;
                    phi_1305_ = vec4<f32>(_e1250, _e1259, _e1268, _e1200.w);
                }
                let _e1272 = phi_1305_;
                phi_1922_ = (vec4<f32>(_e1272.x, _e1272.y, _e1272.z, 1f) * (_e1272.w * (_e1163 * select(1f, 0.25f, _e584))));
            }
            let _e1933 = phi_1922_;
            let _e1934 = (_e1933 * _e579);
            phi_1930_ = false;
            if ((_e114 & 2147483648u) != 0u) {
                phi_1930_ = (_e1934.w > 0.00001f);
            }
            let _e1940 = phi_1930_;
            phi_1974_ = _e1934;
            if _e1940 {
                let _e1945 = clamp((_e1934.xyz / vec3(_e1934.w)), vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
                if (_e1945.x <= 0.0031308f) {
                    phi_1948_ = (_e1945.x * 12.92f);
                } else {
                    phi_1948_ = ((1.055f * pow(max(_e1945.x, 0f), 0.41666666f)) - 0.055f);
                }
                let _e1954 = phi_1948_;
                if (_e1945.y <= 0.0031308f) {
                    phi_1959_ = (_e1945.y * 12.92f);
                } else {
                    phi_1959_ = ((1.055f * pow(max(_e1945.y, 0f), 0.41666666f)) - 0.055f);
                }
                let _e1963 = phi_1959_;
                if (_e1945.z <= 0.0031308f) {
                    phi_1970_ = (_e1945.z * 12.92f);
                } else {
                    phi_1970_ = ((1.055f * pow(max(_e1945.z, 0f), 0.41666666f)) - 0.055f);
                }
                let _e1972 = phi_1970_;
                let _e1974 = (vec3<f32>(_e1954, _e1963, _e1972) * _e1934.w);
                phi_1974_ = vec4<f32>(_e1974.x, _e1974.y, _e1974.z, _e1934.w);
            }
            let _e1981 = phi_1974_;
            phi_1975_ = _e1981;
            break;
        }
    }
    let _e1983 = phi_1975_;
    outvarSV_Target0_ = _e1983;
    return;
}

@fragment
fn ps_main(@location(0) invarTEXCOORD0_: vec2<f32>, @location(1) @interpolate(flat) invarTEXCOORD1_: vec4<f32>, @location(2) @interpolate(flat) invarTEXCOORD2_: vec4<f32>, @location(3) @interpolate(flat) invarTEXCOORD3_: vec4<f32>, @location(4) @interpolate(flat) invarTEXCOORD4_: vec4<f32>, @location(5) @interpolate(flat) invarTEXCOORD5_: vec4<f32>, @location(6) @interpolate(flat) invarTEXCOORD6_: vec4<u32>, @location(7) @interpolate(flat) invarTEXCOORD7_: vec2<f32>, @location(8) @interpolate(flat) invarTEXCOORD8_: vec2<u32>) -> @location(0) vec4<f32> {
    invarTEXCOORD0_1 = invarTEXCOORD0_;
    invarTEXCOORD1_1 = invarTEXCOORD1_;
    invarTEXCOORD2_1 = invarTEXCOORD2_;
    invarTEXCOORD3_1 = invarTEXCOORD3_;
    invarTEXCOORD4_1 = invarTEXCOORD4_;
    invarTEXCOORD5_1 = invarTEXCOORD5_;
    invarTEXCOORD6_1 = invarTEXCOORD6_;
    invarTEXCOORD7_1 = invarTEXCOORD7_;
    invarTEXCOORD8_1 = invarTEXCOORD8_;
    ps_main_1();
    let _e19 = outvarSV_Target0_;
    return _e19;
}
