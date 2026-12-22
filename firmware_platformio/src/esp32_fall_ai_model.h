// esp32_fall_ai_model.h -- TinyML Random Forest Fall Detector for ESP32-S3
// Automatically generated from trained IMU dataset. 100% local edge inference.
#pragma once
#include <Arduino.h>
#include <math.h>

#define AI_FALL_FS_HZ         50
#define AI_TOTAL_SAMPLES      150  // 3.0s window: 50 pre-impact, 100 post-impact
#define AI_PRE_SAMPLES        50   // 1.0s before impact
#define AI_POST_SAMPLES       100  // 2.0s after impact
#define AI_IMPACT_TRIGGER_G   1.6f // |a| >= 1.6g trigger threshold
#define AI_FALL_PROB_THRESH   0.45f // Probability threshold for FALL alert

// Feature Names:
// 0: O_tilt_B (posture tilt late: 1.0s..3.0s)
// 1: O_tilt_A (posture tilt early: 0.3s..1.3s)
// 2: P_late_svm_std (stillness: std of svm late 1.3s..3.0s)
// 3: O_h_over_v (ratio horizontal to vertical peak force)
// 4: O_post_h (horizontal gravity component post-impact)
// 5: O_peak_h (peak horizontal impact force)
// 6: O_post_v (vertical gravity component post-impact)
// 7: O_late_v (vertical gravity component late)
// 8: T_gyro_mean_imp (mean gyro during impact window)
// 9: T_gyro_peak (peak gyro during impact window)

static inline float predict_tree_0(const float* f) {
    if (f[1] <= 42.770834f) {
        if (f[1] <= 0.511643f) {
            return 1.000000f;
        } else {
            return 0.000000f;
        }
    } else {
        return 1.000000f;
    }
}

static inline float predict_tree_1(const float* f) {
    if (f[6] <= 0.683915f) {
        return 1.000000f;
    } else {
        if (f[3] <= 1.599823f) {
            return 0.000000f;
        } else {
            if (f[9] <= 513.093307f) {
                return 1.000000f;
            } else {
                return 0.000000f;
            }
        }
    }
}

static inline float predict_tree_2(const float* f) {
    if (f[8] <= 150.640900f) {
        if (f[1] <= 44.774443f) {
            if (f[0] <= 3.485202f) {
                if (f[1] <= 5.434281f) {
                    return 0.000000f;
                } else {
                    if (f[8] <= 83.868893f) {
                        return 0.000000f;
                    } else {
                        return 1.000000f;
                    }
                }
            } else {
                return 0.000000f;
            }
        } else {
            if (f[6] <= 0.535449f) {
                return 1.000000f;
            } else {
                if (f[6] <= 0.586356f) {
                    return 0.000000f;
                } else {
                    return 1.000000f;
                }
            }
        }
    } else {
        if (f[0] <= 38.125357f) {
            if (f[4] <= 0.182080f) {
                return 1.000000f;
            } else {
                return 0.000000f;
            }
        } else {
            return 1.000000f;
        }
    }
}

static inline float predict_tree_3(const float* f) {
    if (f[0] <= 45.642609f) {
        if (f[3] <= 1.492183f) {
            if (f[2] <= 0.011807f) {
                if (f[6] <= 0.912549f) {
                    return 0.000000f;
                } else {
                    if (f[2] <= 0.010605f) {
                        return 0.000000f;
                    } else {
                        return 1.000000f;
                    }
                }
            } else {
                return 0.000000f;
            }
        } else {
            if (f[3] <= 1.823840f) {
                return 1.000000f;
            } else {
                return 0.000000f;
            }
        }
    } else {
        return 1.000000f;
    }
}

static inline float predict_tree_4(const float* f) {
    if (f[1] <= 42.552832f) {
        return 0.000000f;
    } else {
        if (f[9] <= 446.082748f) {
            if (f[3] <= 1.039798f) {
                return 0.000000f;
            } else {
                return 1.000000f;
            }
        } else {
            return 1.000000f;
        }
    }
}

static inline float predict_tree_5(const float* f) {
    if (f[0] <= 55.772337f) {
        if (f[1] <= 0.511643f) {
            return 1.000000f;
        } else {
            if (f[6] <= 0.964466f) {
                if (f[6] <= 0.948737f) {
                    return 0.000000f;
                } else {
                    return 1.000000f;
                }
            } else {
                return 0.000000f;
            }
        }
    } else {
        return 1.000000f;
    }
}

static inline float predict_tree_6(const float* f) {
    if (f[3] <= 1.118398f) {
        if (f[0] <= 45.219463f) {
            if (f[3] <= 0.041051f) {
                return 1.000000f;
            } else {
                return 0.000000f;
            }
        } else {
            if (f[7] <= 0.642045f) {
                return 1.000000f;
            } else {
                return 0.000000f;
            }
        }
    } else {
        if (f[0] <= 25.899379f) {
            return 0.000000f;
        } else {
            return 1.000000f;
        }
    }
}

static inline float predict_tree_7(const float* f) {
    if (f[0] <= 45.642609f) {
        if (f[4] <= 0.150888f) {
            if (f[1] <= 4.882823f) {
                return 0.000000f;
            } else {
                return 1.000000f;
            }
        } else {
            if (f[3] <= 1.599823f) {
                return 0.000000f;
            } else {
                return 1.000000f;
            }
        }
    } else {
        return 1.000000f;
    }
}

static inline float predict_tree_8(const float* f) {
    if (f[1] <= 61.306696f) {
        if (f[0] <= 33.852718f) {
            if (f[3] <= 0.039605f) {
                return 1.000000f;
            } else {
                if (f[0] <= 3.485202f) {
                    if (f[0] <= 2.912942f) {
                        return 0.000000f;
                    } else {
                        return 1.000000f;
                    }
                } else {
                    return 0.000000f;
                }
            }
        } else {
            if (f[8] <= 166.621361f) {
                return 0.000000f;
            } else {
                return 1.000000f;
            }
        }
    } else {
        return 1.000000f;
    }
}

static inline float predict_tree_9(const float* f) {
    if (f[6] <= 0.415473f) {
        return 1.000000f;
    } else {
        if (f[0] <= 33.852718f) {
            if (f[0] <= 3.485202f) {
                if (f[4] <= 0.150725f) {
                    if (f[7] <= 0.998299f) {
                        return 1.000000f;
                    } else {
                        return 0.000000f;
                    }
                } else {
                    return 0.000000f;
                }
            } else {
                return 0.000000f;
            }
        } else {
            if (f[3] <= 1.337165f) {
                if (f[9] <= 570.269333f) {
                    return 0.000000f;
                } else {
                    return 1.000000f;
                }
            } else {
                return 1.000000f;
            }
        }
    }
}


static inline float predict_fall_ai(const float* f) {
    float sum = 0.0f;
    for (int i = 0; i < 10; ++i) {
        switch (i) {
            case 0: sum += predict_tree_0(f); break;
            case 1: sum += predict_tree_1(f); break;
            case 2: sum += predict_tree_2(f); break;
            case 3: sum += predict_tree_3(f); break;
            case 4: sum += predict_tree_4(f); break;
            case 5: sum += predict_tree_5(f); break;
            case 6: sum += predict_tree_6(f); break;
            case 7: sum += predict_tree_7(f); break;
            case 8: sum += predict_tree_8(f); break;
            case 9: sum += predict_tree_9(f); break;
        }
    }
    return sum / 10.0f;
}

// Lightweight feature extraction function running directly on the circular buffer
static inline void extract_fall_features(
    const float acc[][3],  // 150 samples of (ax, ay, az) in g
    const float gyr[][3],  // 150 samples of (gx, gy, gz) in dps
    int k,                 // Impact index (typically 50)
    float* f               // Output 10 features
) {
    // 1. Pre-impact gravity vector: mean over samples [k-50 .. k-10] (or 0 .. 40)
    float gp[3] = {0.0f, 0.0f, 0.0f};
    int n_pre = 0;
    int pre_start = (k >= 40) ? (k - 40) : 0;
    int pre_end = (k >= 10) ? (k - 10) : 0;
    for (int i = pre_start; i <= pre_end; ++i) {
        gp[0] += acc[i][0]; gp[1] += acc[i][1]; gp[2] += acc[i][2];
        n_pre++;
    }
    if (n_pre > 0) {
        gp[0] /= n_pre; gp[1] /= n_pre; gp[2] /= n_pre;
    }
    float norm_gp = sqrtf(gp[0]*gp[0] + gp[1]*gp[1] + gp[2]*gp[2]) + 1e-9f;
    float u[3] = {gp[0] / norm_gp, gp[1] / norm_gp, gp[2] / norm_gp};

    // 2. Post-impact gravity (A: 0.3s..1.3s = samples [k+15 .. k+65])
    float ga[3] = {0.0f, 0.0f, 0.0f};
    int na = 0;
    for (int i = k + 15; i <= k + 65 && i < 150; ++i) {
        ga[0] += acc[i][0]; ga[1] += acc[i][1]; ga[2] += acc[i][2];
        na++;
    }
    if (na > 0) { ga[0] /= na; ga[1] /= na; ga[2] /= na; }

    // 3. Late gravity (B: 1.0s..3.0s = samples [k+50 .. 149])
    float gb[3] = {0.0f, 0.0f, 0.0f};
    int nb = 0;
    for (int i = k + 50; i < 150; ++i) {
        gb[0] += acc[i][0]; gb[1] += acc[i][1]; gb[2] += acc[i][2];
        nb++;
    }
    if (nb > 0) { gb[0] /= nb; gb[1] /= nb; gb[2] /= nb; }

    // Helper: Angle in degrees between two 3D vectors
    auto calc_angle = [](const float* v1, const float* v2) -> float {
        float dot = v1[0]*v2[0] + v1[1]*v2[1] + v1[2]*v2[2];
        float n1 = sqrtf(v1[0]*v1[0] + v1[1]*v1[1] + v1[2]*v1[2]);
        float n2 = sqrtf(v2[0]*v2[0] + v2[1]*v2[1] + v2[2]*v2[2]);
        float cs = dot / (n1 * n2 + 1e-9f);
        if (cs > 1.0f) cs = 1.0f;
        if (cs < -1.0f) cs = -1.0f;
        return acosf(cs) * 57.2957795f;
    };

    f[0] = calc_angle(gp, gb); // O_tilt_B
    f[1] = calc_angle(gp, ga); // O_tilt_A

    // 4. Vertical (v) and Horizontal (h) projections
    float peak_v = -999.0f, peak_h = 0.0f;
    int imp_start = (k >= 15) ? (k - 15) : 0;
    int imp_end = (k + 15 < 150) ? (k + 15) : 149;
    for (int i = imp_start; i <= imp_end; ++i) {
        float v_val = acc[i][0]*u[0] + acc[i][1]*u[1] + acc[i][2]*u[2];
        float hx = acc[i][0] - v_val*u[0];
        float hy = acc[i][1] - v_val*u[1];
        float hz = acc[i][2] - v_val*u[2];
        float h_val = sqrtf(hx*hx + hy*hy + hz*hz);
        if (v_val > peak_v) peak_v = v_val;
        if (h_val > peak_h) peak_h = h_val;
    }
    f[5] = peak_h; // O_peak_h
    f[3] = peak_h / (fabsf(peak_v) + 1e-3f); // O_h_over_v

    // Post & Late components
    float post_v = 0.0f, post_h = 0.0f;
    for (int i = k + 15; i <= k + 65 && i < 150; ++i) {
        float v_val = acc[i][0]*u[0] + acc[i][1]*u[1] + acc[i][2]*u[2];
        float hx = acc[i][0] - v_val*u[0];
        float hy = acc[i][1] - v_val*u[1];
        float hz = acc[i][2] - v_val*u[2];
        post_v += v_val;
        post_h += sqrtf(hx*hx + hy*hy + hz*hz);
    }
    f[6] = (na > 0) ? (post_v / na) : 0.0f; // O_post_v
    f[4] = (na > 0) ? (post_h / na) : 0.0f; // O_post_h

    float late_v = 0.0f;
    for (int i = k + 50; i < 150; ++i) {
        late_v += acc[i][0]*u[0] + acc[i][1]*u[1] + acc[i][2]*u[2];
    }
    f[7] = (nb > 0) ? (late_v / nb) : 0.0f; // O_late_v

    // 5. Stillness: P_late_svm_std over [k+65 .. 149]
    float svm_sum = 0.0f, svm_sq_sum = 0.0f;
    int n_still = 0;
    for (int i = k + 65; i < 150; ++i) {
        float s = sqrtf(acc[i][0]*acc[i][0] + acc[i][1]*acc[i][1] + acc[i][2]*acc[i][2]);
        svm_sum += s;
        svm_sq_sum += s * s;
        n_still++;
    }
    if (n_still > 1) {
        float mean_s = svm_sum / n_still;
        float var_s = (svm_sq_sum / n_still) - (mean_s * mean_s);
        f[2] = (var_s > 0.0f) ? sqrtf(var_s) : 0.0f; // P_late_svm_std
    } else {
        f[2] = 0.0f;
    }

    // 6. Gyroscope Impact Features over [k-25 .. k+25]
    float gyro_peak = 0.0f, gyro_sum = 0.0f;
    int n_gyro = 0;
    int g_start = (k >= 25) ? (k - 25) : 0;
    int g_end = (k + 25 < 150) ? (k + 25) : 149;
    for (int i = g_start; i <= g_end; ++i) {
        float gm = sqrtf(gyr[i][0]*gyr[i][0] + gyr[i][1]*gyr[i][1] + gyr[i][2]*gyr[i][2]);
        if (gm > gyro_peak) gyro_peak = gm;
        gyro_sum += gm;
        n_gyro++;
    }
    f[9] = gyro_peak; // T_gyro_peak
    f[8] = (n_gyro > 0) ? (gyro_sum / n_gyro) : 0.0f; // T_gyro_mean_imp
}
