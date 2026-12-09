// HLSL source SHA-256 a0efc9662e1d44dea5a93cc32d723e879b3b3a92ff87b72fa015d35b6c57bf54
struct Prim {
    bounds: vec4<f32>,
    clip: vec4<f32>,
    payload: vec4<u32>,
    style: vec4<u32>,
}

struct typeStructuredBufferPrim {
    member: array<Prim>,
}

struct typeStructuredBufferuint {
    member: array<u32>,
}

struct typeGlobalsVS {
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
var<storage> g_prims: typeStructuredBufferPrim;
@group(0) @binding(1)
var<storage> g_prim_depths: typeStructuredBufferuint;
@group(1) @binding(0)
var<uniform> GlobalsVS: typeGlobalsVS;
var<private> global: u32;
var<private> global_1: u32;
var<private> global_2: vec4<f32> = vec4<f32>(0f, 0f, 0f, 1f);
var<private> outvarTEXCOORD0_: vec2<f32>;
var<private> outvarTEXCOORD1_: vec4<f32>;
var<private> outvarTEXCOORD2_: vec4<f32>;
var<private> outvarTEXCOORD3_: vec4<f32>;
var<private> outvarTEXCOORD4_: vec4<f32>;
var<private> outvarTEXCOORD5_: vec4<f32>;
var<private> outvarTEXCOORD6_: vec4<f32>;
var<private> outvarTEXCOORD7_: vec4<f32>;
var<private> outvarTEXCOORD8_: vec4<f32>;
var<private> outvarTEXCOORD9_: vec4<u32>;

fn vs_main_1() {
    var kCorners: array<vec2<f32>, 6>;
    var phi_141_: f32;
    var phi_150_: u32;
    var phi_174_: f32;
    var phi_188_: f32;
    var phi_212_: f32;
    var phi_226_: f32;
    var phi_250_: f32;
    var phi_264_: f32;
    var phi_288_: f32;
    var phi_302_: f32;
    var phi_327_: f32;
    var phi_341_: f32;
    var phi_365_: f32;
    var phi_379_: f32;
    var phi_412_: f32;
    var phi_426_: f32;
    var phi_432_: f32;
    var phi_433_: f32;
    var phi_493_: f32;
    var phi_507_: f32;
    var phi_531_: f32;
    var phi_545_: f32;
    var phi_569_: f32;
    var phi_583_: f32;
    var phi_607_: f32;
    var phi_621_: f32;
    var phi_624_: vec4<f32>;
    var phi_625_: vec4<f32>;
    var phi_650_: f32;
    var phi_661_: f32;
    var phi_672_: f32;
    var phi_699_: f32;
    var phi_710_: f32;
    var phi_721_: f32;
    var phi_725_: vec4<f32>;
    var phi_726_: vec4<f32>;
    var phi_727_: vec4<f32>;
    var phi_755_: f32;
    var phi_766_: f32;
    var phi_777_: f32;
    var phi_780_: vec4<f32>;
    var phi_781_: vec4<f32>;
    var phi_782_: vec4<f32>;
    var phi_830_: f32;
    var phi_841_: f32;
    var phi_852_: f32;
    var phi_855_: vec4<f32>;
    var phi_856_: vec4<f32>;
    var phi_857_: vec4<f32>;
    var phi_858_: vec2<f32>;
    var phi_867_: vec4<f32>;
    var phi_868_: vec4<f32>;
    var phi_869_: vec4<f32>;
    var phi_870_: vec2<f32>;
    var phi_871_: vec2<f32>;
    var phi_883_: f32;
    var phi_926_: f32;
    var phi_937_: f32;
    var phi_948_: f32;
    var phi_975_: f32;
    var phi_986_: f32;
    var phi_997_: f32;

    let _e75 = global;
    let _e76 = global_1;
    let _e78 = GlobalsVS.g_flags;
    let _e80 = ((_e78 & 16777215u) + _e76);
    let _e84 = g_prims.member[_e80].bounds;
    let _e86 = g_prims.member[_e80].clip;
    let _e88 = g_prims.member[_e80].payload;
    let _e90 = g_prims.member[_e80].style;
    let _e92 = (_e90.x & 15u);
    let _e97 = ((_e90.x & 262144u) != 0u);
    if _e97 {
        phi_141_ = 0f;
    } else {
        phi_141_ = (f32(((_e90.x >> bitcast<u32>(20u)) & 4095u)) * select(0.25f, -0.25f, ((_e90.x & 524288u) != 0u)));
    }
    let _e107 = phi_141_;
    if _e97 {
        phi_150_ = ((_e90.x >> bitcast<u32>(20u)) | (((_e90.x >> bitcast<u32>(14u)) & 15u) << bitcast<u32>(12u)));
    } else {
        phi_150_ = 0u;
    }
    let _e117 = phi_150_;
    switch bitcast<i32>(0u) {
        default: {
            let _e123 = ((_e90.w & 32768u) << bitcast<u32>(16u));
            let _e126 = (((_e90.w & 65535u) >> bitcast<u32>(10u)) & 31u);
            let _e127 = (_e90.w & 1023u);
            if (_e126 == 0u) {
                if (_e127 == 0u) {
                    phi_188_ = bitcast<f32>(_e123);
                    break;
                }
                let _e131 = f32(_e127);
                if (_e123 != 0u) {
                    phi_174_ = (_e131 * -0.000000059604645f);
                } else {
                    phi_174_ = (_e131 * 0.000000059604645f);
                }
                let _e136 = phi_174_;
                phi_188_ = _e136;
                break;
            }
            if (_e126 == 31u) {
                phi_188_ = bitcast<f32>(((_e123 | 2139095040u) | (_e127 << bitcast<u32>(13u))));
                break;
            }
            phi_188_ = bitcast<f32>(((_e123 | ((_e126 + 112u) << bitcast<u32>(23u))) | (_e127 << bitcast<u32>(13u))));
            break;
        }
    }
    let _e152 = phi_188_;
    let _e154 = (_e90.w >> bitcast<u32>(16u));
    switch bitcast<i32>(0u) {
        default: {
            let _e159 = ((_e154 & 32768u) << bitcast<u32>(16u));
            let _e162 = (((_e154 & 65535u) >> bitcast<u32>(10u)) & 31u);
            let _e163 = (_e154 & 1023u);
            if (_e162 == 0u) {
                if (_e163 == 0u) {
                    phi_226_ = bitcast<f32>(_e159);
                    break;
                }
                let _e167 = f32(_e163);
                if (_e159 != 0u) {
                    phi_212_ = (_e167 * -0.000000059604645f);
                } else {
                    phi_212_ = (_e167 * 0.000000059604645f);
                }
                let _e172 = phi_212_;
                phi_226_ = _e172;
                break;
            }
            if (_e162 == 31u) {
                phi_226_ = bitcast<f32>(((_e159 | 2139095040u) | (_e163 << bitcast<u32>(13u))));
                break;
            }
            phi_226_ = bitcast<f32>(((_e159 | ((_e162 + 112u) << bitcast<u32>(23u))) | (_e163 << bitcast<u32>(13u))));
            break;
        }
    }
    let _e188 = phi_226_;
    let _e190 = (_e88.z & 65535u);
    switch bitcast<i32>(0u) {
        default: {
            let _e194 = ((_e88.z & 32768u) << bitcast<u32>(16u));
            let _e197 = ((_e190 >> bitcast<u32>(10u)) & 31u);
            let _e198 = (_e88.z & 1023u);
            if (_e197 == 0u) {
                if (_e198 == 0u) {
                    phi_264_ = bitcast<f32>(_e194);
                    break;
                }
                let _e202 = f32(_e198);
                if (_e194 != 0u) {
                    phi_250_ = (_e202 * -0.000000059604645f);
                } else {
                    phi_250_ = (_e202 * 0.000000059604645f);
                }
                let _e207 = phi_250_;
                phi_264_ = _e207;
                break;
            }
            if (_e197 == 31u) {
                phi_264_ = bitcast<f32>(((_e194 | 2139095040u) | (_e198 << bitcast<u32>(13u))));
                break;
            }
            phi_264_ = bitcast<f32>(((_e194 | ((_e197 + 112u) << bitcast<u32>(23u))) | (_e198 << bitcast<u32>(13u))));
            break;
        }
    }
    let _e223 = phi_264_;
    let _e225 = (_e88.z >> bitcast<u32>(16u));
    let _e226 = (_e225 & 65535u);
    switch bitcast<i32>(0u) {
        default: {
            let _e230 = ((_e225 & 32768u) << bitcast<u32>(16u));
            let _e233 = ((_e226 >> bitcast<u32>(10u)) & 31u);
            let _e234 = (_e225 & 1023u);
            if (_e233 == 0u) {
                if (_e234 == 0u) {
                    phi_302_ = bitcast<f32>(_e230);
                    break;
                }
                let _e238 = f32(_e234);
                if (_e230 != 0u) {
                    phi_288_ = (_e238 * -0.000000059604645f);
                } else {
                    phi_288_ = (_e238 * 0.000000059604645f);
                }
                let _e243 = phi_288_;
                phi_302_ = _e243;
                break;
            }
            if (_e233 == 31u) {
                phi_302_ = bitcast<f32>(((_e230 | 2139095040u) | (_e234 << bitcast<u32>(13u))));
                break;
            }
            phi_302_ = bitcast<f32>(((_e230 | ((_e233 + 112u) << bitcast<u32>(23u))) | (_e234 << bitcast<u32>(13u))));
            break;
        }
    }
    let _e259 = phi_302_;
    let _e260 = vec2<f32>(_e223, _e259);
    switch bitcast<i32>(0u) {
        default: {
            let _e266 = ((_e88.w & 32768u) << bitcast<u32>(16u));
            let _e269 = (((_e88.w & 65535u) >> bitcast<u32>(10u)) & 31u);
            let _e270 = (_e88.w & 1023u);
            if (_e269 == 0u) {
                if (_e270 == 0u) {
                    phi_341_ = bitcast<f32>(_e266);
                    break;
                }
                let _e274 = f32(_e270);
                if (_e266 != 0u) {
                    phi_327_ = (_e274 * -0.000000059604645f);
                } else {
                    phi_327_ = (_e274 * 0.000000059604645f);
                }
                let _e279 = phi_327_;
                phi_341_ = _e279;
                break;
            }
            if (_e269 == 31u) {
                phi_341_ = bitcast<f32>(((_e266 | 2139095040u) | (_e270 << bitcast<u32>(13u))));
                break;
            }
            phi_341_ = bitcast<f32>(((_e266 | ((_e269 + 112u) << bitcast<u32>(23u))) | (_e270 << bitcast<u32>(13u))));
            break;
        }
    }
    let _e295 = phi_341_;
    let _e297 = (_e88.w >> bitcast<u32>(16u));
    switch bitcast<i32>(0u) {
        default: {
            let _e302 = ((_e297 & 32768u) << bitcast<u32>(16u));
            let _e305 = (((_e297 & 65535u) >> bitcast<u32>(10u)) & 31u);
            let _e306 = (_e297 & 1023u);
            if (_e305 == 0u) {
                if (_e306 == 0u) {
                    phi_379_ = bitcast<f32>(_e302);
                    break;
                }
                let _e310 = f32(_e306);
                if (_e302 != 0u) {
                    phi_365_ = (_e310 * -0.000000059604645f);
                } else {
                    phi_365_ = (_e310 * 0.000000059604645f);
                }
                let _e315 = phi_365_;
                phi_379_ = _e315;
                break;
            }
            if (_e305 == 31u) {
                phi_379_ = bitcast<f32>(((_e302 | 2139095040u) | (_e306 << bitcast<u32>(13u))));
                break;
            }
            phi_379_ = bitcast<f32>(((_e302 | ((_e305 + 112u) << bitcast<u32>(23u))) | (_e306 << bitcast<u32>(13u))));
            break;
        }
    }
    let _e331 = phi_379_;
    let _e332 = vec2<f32>(_e295, _e331);
    let _e333 = (_e92 == 11u);
    if _e333 {
        phi_433_ = 1f;
    } else {
        phi_432_ = 0f;
        if (_e92 == 12u) {
            let _e337 = (_e88.y >> bitcast<u32>(16u));
            switch bitcast<i32>(0u) {
                default: {
                    let _e342 = ((_e337 & 32768u) << bitcast<u32>(16u));
                    let _e345 = (((_e337 & 65535u) >> bitcast<u32>(10u)) & 31u);
                    let _e346 = (_e337 & 1023u);
                    if (_e345 == 0u) {
                        if (_e346 == 0u) {
                            phi_426_ = bitcast<f32>(_e342);
                            break;
                        }
                        let _e350 = f32(_e346);
                        if (_e342 != 0u) {
                            phi_412_ = (_e350 * -0.000000059604645f);
                        } else {
                            phi_412_ = (_e350 * 0.000000059604645f);
                        }
                        let _e355 = phi_412_;
                        phi_426_ = _e355;
                        break;
                    }
                    if (_e345 == 31u) {
                        phi_426_ = bitcast<f32>(((_e342 | 2139095040u) | (_e346 << bitcast<u32>(13u))));
                        break;
                    }
                    phi_426_ = bitcast<f32>(((_e342 | ((_e345 + 112u) << bitcast<u32>(23u))) | (_e346 << bitcast<u32>(13u))));
                    break;
                }
            }
            let _e371 = phi_426_;
            phi_432_ = max((max(_e371, 1f) + 2f), ((_e188 * 0.5f) + 1f));
        }
        let _e378 = phi_432_;
        phi_433_ = _e378;
    }
    let _e380 = phi_433_;
    kCorners = array<vec2<f32>, 6>(vec2<f32>(0f, 0f), vec2<f32>(1f, 0f), vec2<f32>(1f, 1f), vec2<f32>(0f, 0f), vec2<f32>(1f, 1f), vec2<f32>(0f, 1f));
    let _e383 = kCorners[(_e75 % 6u)];
    let _e384 = _e84.xy;
    let _e385 = vec2(_e380);
    let _e389 = max((_e384 - _e385), (_e86.xy - vec2<f32>(1f, 1f)));
    let _e397 = mix(_e389, max(min(((_e384 + _e84.zw) + _e385), (_e86.zw + vec2<f32>(1f, 1f))), _e389), _e383);
    let _e398 = vec4<f32>(0f, 1f, _e152, _e188);
    if (_e92 == 6u) {
        phi_867_ = _e398;
        phi_868_ = vec4<f32>(bitcast<f32>(_e88.x), bitcast<f32>(_e88.y), _e223, _e259);
        phi_869_ = vec4<f32>(_e295, _e331, 0f, 0f);
        phi_870_ = _e332;
        phi_871_ = _e260;
    } else {
        let _e400 = (_e92 == 7u);
        if _e400 {
            let _e712 = (vec2<f32>(f32((_e88.x & 65535u)), f32(((_e88.x >> bitcast<u32>(16u)) & 65535u))) * 0.000015259022f);
            let _e721 = (vec2<f32>(f32((_e88.y & 65535u)), f32(((_e88.y >> bitcast<u32>(16u)) & 65535u))) * 0.000015259022f);
            let _e744 = (vec4<f32>(f32((_e88.w & 255u)), f32(((_e88.w >> bitcast<u32>(8u)) & 255u)), f32((_e297 & 255u)), f32(((_e88.w >> bitcast<u32>(24u)) & 255u))) * 0.003921569f);
            if (_e744.x <= 0.04045f) {
                phi_830_ = (_e744.x * 0.07739938f);
            } else {
                phi_830_ = pow(max(((_e744.x + 0.055f) * 0.94786733f), 0f), 2.4f);
            }
            let _e753 = phi_830_;
            if (_e744.y <= 0.04045f) {
                phi_841_ = (_e744.y * 0.07739938f);
            } else {
                phi_841_ = pow(max(((_e744.y + 0.055f) * 0.94786733f), 0f), 2.4f);
            }
            let _e762 = phi_841_;
            if (_e744.z <= 0.04045f) {
                phi_852_ = (_e744.z * 0.07739938f);
            } else {
                phi_852_ = pow(max(((_e744.z + 0.055f) * 0.94786733f), 0f), 2.4f);
            }
            let _e771 = phi_852_;
            phi_855_ = _e398;
            phi_856_ = vec4<f32>(_e712.x, _e712.y, _e721.x, _e721.y);
            phi_857_ = vec4<f32>(_e753, _e762, _e771, _e744.w);
            phi_858_ = (vec2<f32>(f32(_e190), f32(_e226)) * 0.000015259022f);
        } else {
            if (_e92 == 8u) {
                let _e668 = (vec4<f32>(f32((_e88.w & 255u)), f32(((_e88.w >> bitcast<u32>(8u)) & 255u)), f32((_e297 & 255u)), f32(((_e88.w >> bitcast<u32>(24u)) & 255u))) * 0.003921569f);
                if (_e668.x <= 0.04045f) {
                    phi_755_ = (_e668.x * 0.07739938f);
                } else {
                    phi_755_ = pow(max(((_e668.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                }
                let _e677 = phi_755_;
                if (_e668.y <= 0.04045f) {
                    phi_766_ = (_e668.y * 0.07739938f);
                } else {
                    phi_766_ = pow(max(((_e668.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                }
                let _e686 = phi_766_;
                if (_e668.z <= 0.04045f) {
                    phi_777_ = (_e668.z * 0.07739938f);
                } else {
                    phi_777_ = pow(max(((_e668.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                }
                let _e695 = phi_777_;
                phi_780_ = _e398;
                phi_781_ = vec4<f32>(bitcast<f32>(_e88.x), bitcast<f32>(_e88.y), _e223, _e259);
                phi_782_ = vec4<f32>(_e677, _e686, _e695, _e668.w);
            } else {
                if _e333 {
                    let _e567 = (vec4<f32>(f32((_e88.x & 255u)), f32(((_e88.x >> bitcast<u32>(8u)) & 255u)), f32(((_e88.x >> bitcast<u32>(16u)) & 255u)), f32(((_e88.x >> bitcast<u32>(24u)) & 255u))) * 0.003921569f);
                    if (_e567.x <= 0.04045f) {
                        phi_650_ = (_e567.x * 0.07739938f);
                    } else {
                        phi_650_ = pow(max(((_e567.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e576 = phi_650_;
                    if (_e567.y <= 0.04045f) {
                        phi_661_ = (_e567.y * 0.07739938f);
                    } else {
                        phi_661_ = pow(max(((_e567.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e585 = phi_661_;
                    if (_e567.z <= 0.04045f) {
                        phi_672_ = (_e567.z * 0.07739938f);
                    } else {
                        phi_672_ = pow(max(((_e567.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e594 = phi_672_;
                    let _e613 = (vec4<f32>(f32((_e88.y & 255u)), f32(((_e88.y >> bitcast<u32>(8u)) & 255u)), f32(((_e88.y >> bitcast<u32>(16u)) & 255u)), f32(((_e88.y >> bitcast<u32>(24u)) & 255u))) * 0.003921569f);
                    if (_e613.x <= 0.04045f) {
                        phi_699_ = (_e613.x * 0.07739938f);
                    } else {
                        phi_699_ = pow(max(((_e613.x + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e622 = phi_699_;
                    if (_e613.y <= 0.04045f) {
                        phi_710_ = (_e613.y * 0.07739938f);
                    } else {
                        phi_710_ = pow(max(((_e613.y + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e631 = phi_710_;
                    if (_e613.z <= 0.04045f) {
                        phi_721_ = (_e613.z * 0.07739938f);
                    } else {
                        phi_721_ = pow(max(((_e613.z + 0.055f) * 0.94786733f), 0f), 2.4f);
                    }
                    let _e640 = phi_721_;
                    phi_725_ = vec4<f32>(_e152, _e188, 0f, 0f);
                    phi_726_ = vec4<f32>(_e622, _e631, _e640, _e613.w);
                    phi_727_ = vec4<f32>(_e576, _e585, _e594, _e567.w);
                } else {
                    phi_624_ = _e398;
                    phi_625_ = vec4<f32>(0f, 0f, 1f, 1f);
                    if (_e92 == 12u) {
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e408 = ((_e88.x & 32768u) << bitcast<u32>(16u));
                                let _e411 = (((_e88.x & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e412 = (_e88.x & 1023u);
                                if (_e411 == 0u) {
                                    if (_e412 == 0u) {
                                        phi_507_ = bitcast<f32>(_e408);
                                        break;
                                    }
                                    let _e416 = f32(_e412);
                                    if (_e408 != 0u) {
                                        phi_493_ = (_e416 * -0.000000059604645f);
                                    } else {
                                        phi_493_ = (_e416 * 0.000000059604645f);
                                    }
                                    let _e421 = phi_493_;
                                    phi_507_ = _e421;
                                    break;
                                }
                                if (_e411 == 31u) {
                                    phi_507_ = bitcast<f32>(((_e408 | 2139095040u) | (_e412 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_507_ = bitcast<f32>(((_e408 | ((_e411 + 112u) << bitcast<u32>(23u))) | (_e412 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e437 = phi_507_;
                        let _e439 = (_e88.x >> bitcast<u32>(16u));
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e444 = ((_e439 & 32768u) << bitcast<u32>(16u));
                                let _e447 = (((_e439 & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e448 = (_e439 & 1023u);
                                if (_e447 == 0u) {
                                    if (_e448 == 0u) {
                                        phi_545_ = bitcast<f32>(_e444);
                                        break;
                                    }
                                    let _e452 = f32(_e448);
                                    if (_e444 != 0u) {
                                        phi_531_ = (_e452 * -0.000000059604645f);
                                    } else {
                                        phi_531_ = (_e452 * 0.000000059604645f);
                                    }
                                    let _e457 = phi_531_;
                                    phi_545_ = _e457;
                                    break;
                                }
                                if (_e447 == 31u) {
                                    phi_545_ = bitcast<f32>(((_e444 | 2139095040u) | (_e448 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_545_ = bitcast<f32>(((_e444 | ((_e447 + 112u) << bitcast<u32>(23u))) | (_e448 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e473 = phi_545_;
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e479 = ((_e88.y & 32768u) << bitcast<u32>(16u));
                                let _e482 = (((_e88.y & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e483 = (_e88.y & 1023u);
                                if (_e482 == 0u) {
                                    if (_e483 == 0u) {
                                        phi_583_ = bitcast<f32>(_e479);
                                        break;
                                    }
                                    let _e487 = f32(_e483);
                                    if (_e479 != 0u) {
                                        phi_569_ = (_e487 * -0.000000059604645f);
                                    } else {
                                        phi_569_ = (_e487 * 0.000000059604645f);
                                    }
                                    let _e492 = phi_569_;
                                    phi_583_ = _e492;
                                    break;
                                }
                                if (_e482 == 31u) {
                                    phi_583_ = bitcast<f32>(((_e479 | 2139095040u) | (_e483 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_583_ = bitcast<f32>(((_e479 | ((_e482 + 112u) << bitcast<u32>(23u))) | (_e483 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e508 = phi_583_;
                        let _e510 = (_e88.y >> bitcast<u32>(16u));
                        switch bitcast<i32>(0u) {
                            default: {
                                let _e515 = ((_e510 & 32768u) << bitcast<u32>(16u));
                                let _e518 = (((_e510 & 65535u) >> bitcast<u32>(10u)) & 31u);
                                let _e519 = (_e510 & 1023u);
                                if (_e518 == 0u) {
                                    if (_e519 == 0u) {
                                        phi_621_ = bitcast<f32>(_e515);
                                        break;
                                    }
                                    let _e523 = f32(_e519);
                                    if (_e515 != 0u) {
                                        phi_607_ = (_e523 * -0.000000059604645f);
                                    } else {
                                        phi_607_ = (_e523 * 0.000000059604645f);
                                    }
                                    let _e528 = phi_607_;
                                    phi_621_ = _e528;
                                    break;
                                }
                                if (_e518 == 31u) {
                                    phi_621_ = bitcast<f32>(((_e515 | 2139095040u) | (_e519 << bitcast<u32>(13u))));
                                    break;
                                }
                                phi_621_ = bitcast<f32>(((_e515 | ((_e518 + 112u) << bitcast<u32>(23u))) | (_e519 << bitcast<u32>(13u))));
                                break;
                            }
                        }
                        let _e544 = phi_621_;
                        phi_624_ = vec4<f32>(_e152, _e188, 0f, 0f);
                        phi_625_ = vec4<f32>(_e437, _e473, _e508, _e544);
                    }
                    let _e548 = phi_624_;
                    let _e550 = phi_625_;
                    phi_725_ = _e548;
                    phi_726_ = _e550;
                    phi_727_ = vec4<f32>(0f, 0f, 0f, 0f);
                }
                let _e645 = phi_725_;
                let _e647 = phi_726_;
                let _e649 = phi_727_;
                phi_780_ = _e645;
                phi_781_ = _e647;
                phi_782_ = _e649;
            }
            let _e699 = phi_780_;
            let _e701 = phi_781_;
            let _e703 = phi_782_;
            phi_855_ = _e699;
            phi_856_ = _e701;
            phi_857_ = _e703;
            phi_858_ = _e260;
        }
        let _e775 = phi_855_;
        let _e777 = phi_856_;
        let _e779 = phi_857_;
        let _e781 = phi_858_;
        phi_867_ = _e775;
        phi_868_ = _e777;
        phi_869_ = _e779;
        phi_870_ = select(_e332, vec2<f32>(0f, 0f), vec2(_e400));
        phi_871_ = _e781;
    }
    let _e791 = phi_867_;
    let _e793 = phi_868_;
    let _e795 = phi_869_;
    let _e797 = phi_870_;
    let _e799 = phi_871_;
    if ((_e78 & 1073741824u) != 0u) {
        let _e804 = g_prim_depths.member[_e80];
        phi_883_ = (1f - (f32((_e804 + 1u)) * 0.00000011920929f));
    } else {
        phi_883_ = 0f;
    }
    let _e810 = phi_883_;
    let _e814 = GlobalsVS.g_inv_viewport_size[0i];
    let _e821 = GlobalsVS.g_inv_viewport_size[1i];
    let _e847 = (vec4<f32>(f32((_e90.y & 255u)), f32(((_e90.y >> bitcast<u32>(8u)) & 255u)), f32(((_e90.y >> bitcast<u32>(16u)) & 255u)), f32(((_e90.y >> bitcast<u32>(24u)) & 255u))) * 0.003921569f);
    if (_e847.x <= 0.04045f) {
        phi_926_ = (_e847.x * 0.07739938f);
    } else {
        phi_926_ = pow(max(((_e847.x + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e856 = phi_926_;
    if (_e847.y <= 0.04045f) {
        phi_937_ = (_e847.y * 0.07739938f);
    } else {
        phi_937_ = pow(max(((_e847.y + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e865 = phi_937_;
    if (_e847.z <= 0.04045f) {
        phi_948_ = (_e847.z * 0.07739938f);
    } else {
        phi_948_ = pow(max(((_e847.z + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e874 = phi_948_;
    let _e893 = (vec4<f32>(f32((_e90.z & 255u)), f32(((_e90.z >> bitcast<u32>(8u)) & 255u)), f32(((_e90.z >> bitcast<u32>(16u)) & 255u)), f32(((_e90.z >> bitcast<u32>(24u)) & 255u))) * 0.003921569f);
    if (_e893.x <= 0.04045f) {
        phi_975_ = (_e893.x * 0.07739938f);
    } else {
        phi_975_ = pow(max(((_e893.x + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e902 = phi_975_;
    if (_e893.y <= 0.04045f) {
        phi_986_ = (_e893.y * 0.07739938f);
    } else {
        phi_986_ = pow(max(((_e893.y + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e911 = phi_986_;
    if (_e893.z <= 0.04045f) {
        phi_997_ = (_e893.z * 0.07739938f);
    } else {
        phi_997_ = pow(max(((_e893.z + 0.055f) * 0.94786733f), 0f), 2.4f);
    }
    let _e920 = phi_997_;
    global_2 = vec4<f32>((((_e397.x * _e814) * 2f) - 1f), (1f - ((_e397.y * _e821) * 2f)), _e810, 1f);
    outvarTEXCOORD0_ = _e397;
    outvarTEXCOORD1_ = _e84;
    outvarTEXCOORD2_ = _e86;
    outvarTEXCOORD3_ = vec4<f32>(_e799.x, _e799.y, _e797.x, _e797.y);
    outvarTEXCOORD4_ = vec4<f32>(_e856, _e865, _e874, _e847.w);
    outvarTEXCOORD5_ = _e795;
    outvarTEXCOORD6_ = vec4<f32>(_e902, _e911, _e920, _e893.w);
    outvarTEXCOORD7_ = _e793;
    outvarTEXCOORD8_ = _e791;
    outvarTEXCOORD9_ = vec4<u32>(_e92, (((_e90.x >> bitcast<u32>(4u)) & 63u) | (_e78 & 2147483648u)), _e117, bitcast<u32>(_e107));
    return;
}

@vertex
fn vs_main(@builtin(vertex_index) param: u32, @builtin(instance_index) param_1: u32) -> VertexOutput {
    global = param;
    global_1 = param_1;
    vs_main_1();
    let _e15 = global_2;
    let _e16 = outvarTEXCOORD0_;
    let _e17 = outvarTEXCOORD1_;
    let _e18 = outvarTEXCOORD2_;
    let _e19 = outvarTEXCOORD3_;
    let _e20 = outvarTEXCOORD4_;
    let _e21 = outvarTEXCOORD5_;
    let _e22 = outvarTEXCOORD6_;
    let _e23 = outvarTEXCOORD7_;
    let _e24 = outvarTEXCOORD8_;
    let _e25 = outvarTEXCOORD9_;
    return VertexOutput(_e15, _e16, _e17, _e18, _e19, _e20, _e21, _e22, _e23, _e24, _e25);
}
