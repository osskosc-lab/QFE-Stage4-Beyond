#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <stdint.h>
#include <omp.h>
#include "qfe_core.h"

/* Stage IV-C: Coupled N-Node Network QFE
 *   dm_i = (r_ig - g) m_i + a m_i^3 - b m_i^5 + h_i + g u_i - J (L_tilde m)_i + sigma_m dW_i
 *   du_i = ((m_i - u_i)/tau_u) dt + sigma_u dW_{u,i}
 *   dq_i = (r_p0 + c_p m_i^2) q_i - a_p q_i^3 - J_p (L_tilde q)_i + sigma_p dW_{p,i}
 * Normalized graph Laplacian: L_tilde = (D - W) / d_bar.
 * Strictly L0-L3 operational strata (EXISTING_THEORY_SUFFICIENT). */

#define MAX_N 16

typedef enum {
    TOPO_COMPLETE = 0,
    TOPO_RING = 1,
    TOPO_MODULAR_2XK4 = 2
} topo_t;

static double build_norm_laplacian(topo_t topo, int N, double *L_tilde, double *out_dbar) {
    double W[MAX_N * MAX_N] = {0};
    double deg[MAX_N] = {0};
    if (topo == TOPO_COMPLETE) {
        for (int i = 0; i < N; i++) {
            for (int j = 0; j < N; j++) {
                if (i != j) W[i * N + j] = 1.0;
            }
        }
    } else if (topo == TOPO_RING) {
        for (int i = 0; i < N; i++) {
            int j1 = (i + 1) % N;
            int j2 = (i - 1 + N) % N;
            W[i * N + j1] = 1.0;
            W[i * N + j2] = 1.0;
        }
    } else {
        /* Modular 2 x K4 linked by bridge (3,4) with weight w_b = 0.2 */
        for (int c = 0; c < 2; c++) {
            int off = c * 4;
            for (int i = 0; i < 4; i++) {
                for (int j = 0; j < 4; j++) {
                    if (i != j) W[(off + i) * N + (off + j)] = 1.0;
                }
            }
        }
        W[3 * N + 4] = 0.2;
        W[4 * N + 3] = 0.2;
    }
    double dsum = 0.0;
    for (int i = 0; i < N; i++) {
        for (int j = 0; j < N; j++) deg[i] += W[i * N + j];
        dsum += deg[i];
    }
    double dbar = (dsum > 0.0) ? (dsum / (double)N) : 1.0;
    if (out_dbar) *out_dbar = dbar;
    for (int i = 0; i < N; i++) {
        for (int j = 0; j < N; j++) {
            L_tilde[i * N + j] = ((i == j ? deg[i] : 0.0) - W[i * N + j]) / dbar;
        }
    }
    if (N <= 1) return 0.0;
    double evals[32];
    jacobi_eigen_asc(N, L_tilde, evals);
    return evals[1]; /* Fiedler value lambda_2 */
}

static void run_network_ensemble(
    uint64_t seed_base, uint64_t stream_id,
    int N, const double *L_tilde, double J, double J_perp, int use_fiber,
    const double *h_vec, double tau_u, double theta_u, double T_sim, double dt, int n_traj,
    int *out_unanimous_pos, int *out_unanimous_neg, int *out_mf_pos, int *out_chimera,
    double *out_sync_var, double *out_mbar, int *out_qbin /* N * n_traj or NULL */,
    double *out_mag_q, int *out_nans)
{
    const double r_ig = qfe_r_eff(2.0);
    const double r_ig_g = r_ig - QFE_G;
    const double sqrt_dt = sqrt(dt);
    const double sigma_m = sqrt(2.0 * QFE_D_DIFF);
    const double sigma_u = (theta_u > 0.0) ? sqrt(2.0 * theta_u * QFE_D_DIFF / (QFE_G * tau_u)) : 0.0;
    const double sigma_p = sqrt(2.0 * QFE_D_PERP);
    const int steps = (int)llround(T_sim / dt);

    int unan_pos = 0, unan_neg = 0, mf_pos = 0, chimera = 0, nans = 0;
    double var_sum = 0.0, mag_q_sum = 0.0;

    #pragma omp parallel for schedule(static) reduction(+:unan_pos,unan_neg,mf_pos,chimera,nans,var_sum,mag_q_sum)
    for (int tr = 0; tr < n_traj; tr++) {
        rng_t rng;
        rng_seed(&rng, seed_base, stream_id, (uint64_t)tr);
        double m[MAX_N] = {0.0}, u[MAX_N] = {0.0}, q[MAX_N] = {0.0};
        double mn[MAX_N], un[MAX_N], qn[MAX_N];

        for (int s = 0; s < steps; s++) {
            for (int i = 0; i < N; i++) {
                double mi = m[i];
                double m2 = mi * mi;
                double coup_m = 0.0;
                if (J > 0.0 && N > 1) {
                    const double *row = L_tilde + i * N;
                    for (int j = 0; j < N; j++) coup_m += row[j] * m[j];
                }
                double dm = (r_ig_g * mi + QFE_A * m2 * mi - QFE_B * m2 * m2 * mi + h_vec[i] + QFE_G * u[i] - J * coup_m) * dt
                            + sigma_m * sqrt_dt * rng_normal(&rng);
                double du = ((mi - u[i]) / tau_u) * dt;
                if (sigma_u > 0.0) du += sigma_u * sqrt_dt * rng_normal(&rng);
                mn[i] = qfe_clamp(mi + dm, QFE_M_BOX);
                un[i] = qfe_clamp(u[i] + du, QFE_M_BOX);

                if (use_fiber) {
                    double qi = q[i];
                    double coup_q = 0.0;
                    if (J_perp > 0.0 && N > 1) {
                        const double *row = L_tilde + i * N;
                        for (int j = 0; j < N; j++) coup_q += row[j] * q[j];
                    }
                    double rp = QFE_R_PERP0 + QFE_C_PERP * m2;
                    double dq = (rp * qi - QFE_A_PERP * qi * qi * qi - J_perp * coup_q) * dt
                                + sigma_p * sqrt_dt * rng_normal(&rng);
                    qn[i] = qfe_clamp(qi + dq, QFE_M_PERP);
                }
            }
            for (int i = 0; i < N; i++) {
                m[i] = mn[i];
                u[i] = un[i];
                if (use_fiber) q[i] = qn[i];
            }
        }

        int bad = 0, cnt_pos = 0, cnt_neg = 0;
        double mbar = 0.0, s_mag = 0.0;
        for (int i = 0; i < N; i++) {
            if (!isfinite(m[i]) || !isfinite(u[i]) || (use_fiber && !isfinite(q[i]))) bad = 1;
            mbar += m[i];
            if (m[i] > 0.5) cnt_pos++;
            else if (m[i] < -0.5) cnt_neg++;
            if (use_fiber) {
                int qb = (q[i] > 0.0) ? 1 : 0;
                if (out_qbin) out_qbin[i * n_traj + tr] = qb;
                s_mag += qb ? 1.0 : -1.0;
            }
        }
        if (bad) nans++;
        mbar /= (double)N;
        if (out_mbar) out_mbar[tr] = mbar;
        double v = 0.0;
        for (int i = 0; i < N; i++) {
            double d = m[i] - mbar;
            v += d * d;
        }
        var_sum += v / (double)N;
        if (cnt_pos == N) unan_pos++;
        if (cnt_neg == N) unan_neg++;
        if (mbar > 0.5) mf_pos++;
        if (cnt_pos > 0 && cnt_neg > 0) chimera++;
        if (use_fiber) mag_q_sum += fabs(s_mag) / (double)N;
    }

    *out_unanimous_pos = unan_pos;
    *out_unanimous_neg = unan_neg;
    *out_mf_pos = mf_pos;
    *out_chimera = chimera;
    *out_sync_var = var_sum / (double)n_traj;
    *out_mag_q = use_fiber ? (mag_q_sum / (double)n_traj) : 0.0;
    *out_nans = nans;
}

static void export_modular_trajectory(FILE *fp, uint64_t seed_base, uint64_t stream_id,
                                      uint64_t traj_id, const double *L_tilde, double J, const char *label) {
    const int N = 8;
    const double dt = 0.01;
    const double sqrt_dt = sqrt(dt);
    const double r_ig_g = qfe_r_eff(2.0) - QFE_G;
    const double sigma_m = sqrt(2.0 * QFE_D_DIFF);
    const int steps = (int)llround(5360.0 / dt);
    const int sample_every = 2000; /* every 20.0 time units -> 269 points */

    rng_t rng;
    rng_seed(&rng, seed_base, stream_id, traj_id);
    double m[8] = {0}, u[8] = {0}, mn[8], un[8];

    fprintf(fp, "    {\"label\": \"%s\", \"J\": %.2f, \"traj_id\": %llu, \"samples\": [", label, J, (unsigned long long)traj_id);
    int first = 1;
    for (int s = 0; s <= steps; s++) {
        if (s % sample_every == 0) {
            fprintf(fp, "%s{\"t\": %.0f, \"m\": [", first ? "" : ",", s * dt);
            for (int i = 0; i < N; i++) fprintf(fp, "%.3f%s", m[i], i < N - 1 ? "," : "");
            fprintf(fp, "]}");
            first = 0;
        }
        if (s == steps) break;
        for (int i = 0; i < N; i++) {
            double mi = m[i], m2 = mi * mi;
            double coup = 0.0;
            for (int j = 0; j < N; j++) coup += L_tilde[i * N + j] * m[j];
            double dm = (r_ig_g * mi + QFE_A * m2 * mi - QFE_B * m2 * m2 * mi + QFE_H_TILDE + QFE_G * u[i] - J * coup) * dt
                        + sigma_m * sqrt_dt * rng_normal(&rng);
            double du = ((mi - u[i]) / QFE_TAU_U) * dt;
            mn[i] = qfe_clamp(mi + dm, QFE_M_BOX);
            un[i] = qfe_clamp(u[i] + du, QFE_M_BOX);
        }
        for (int i = 0; i < N; i++) { m[i] = mn[i]; u[i] = un[i]; }
    }
    fprintf(fp, "]}");
}

int main(void) {
    const uint64_t seed_base = 2026123003ULL;
    const double dt = 0.01;
    const double r_ig = qfe_r_eff(2.0);
    const double lam_cool = (QFE_G - r_ig) * (QFE_G - r_ig) * QFE_TAU_U / QFE_G;
    const double z0_45 = QFE_H_TILDE * sqrt((QFE_G - r_ig) * QFE_TAU_U / (QFE_D_DIFF * r_ig));
    const double z0_8  = QFE_H_TILDE * sqrt((QFE_G - r_ig) * 8.0 / (QFE_D_DIFF * r_ig));
    int total_nans = 0;

    FILE *fp = fopen("../results/stage4c_network.json", "w");
    if (!fp) { perror("fopen stage4c_network.json"); return 1; }
    fprintf(fp, "{\n");
    fprintf(fp, "  \"stage\": \"Stage IV-C (Coupled N-Node Network QFE)\",\n");
    fprintf(fp, "  \"epistemic_scope\": \"L0-L3\",\n");
    fprintf(fp, "  \"two_ledger_tag\": \"EXISTING_THEORY_SUFFICIENT\",\n");
    fprintf(fp, "  \"seed_base\": %llu,\n", (unsigned long long)seed_base);
    fprintf(fp, "  \"dt\": %.4f,\n", dt);

    /* ---- Topology Metadata ---- */
    double L_k8[MAX_N * MAX_N], L_c8[MAX_N * MAX_N], L_mod[MAX_N * MAX_N];
    double db_k8, db_c8, db_mod;
    double lam2_k8  = build_norm_laplacian(TOPO_COMPLETE, 8, L_k8, &db_k8);
    double lam2_c8  = build_norm_laplacian(TOPO_RING, 8, L_c8, &db_c8);
    double lam2_mod = build_norm_laplacian(TOPO_MODULAR_2XK4, 8, L_mod, &db_mod);
    double Jc_k8 = r_ig / lam2_k8;
    double Jc_c8 = r_ig / lam2_c8;
    double Jc_mod = r_ig / lam2_mod;

    fprintf(fp, "  \"topologies\": [\n");
    fprintf(fp, "    {\"name\": \"complete_K8\", \"N\": 8, \"d_bar\": %.4f, \"lambda2\": %.6f, \"Jc_theory\": %.6f},\n", db_k8, lam2_k8, Jc_k8);
    fprintf(fp, "    {\"name\": \"ring_C8\", \"N\": 8, \"d_bar\": %.4f, \"lambda2\": %.6f, \"Jc_theory\": %.6f},\n", db_c8, lam2_c8, Jc_c8);
    fprintf(fp, "    {\"name\": \"modular_2xK4\", \"N\": 8, \"d_bar\": %.4f, \"lambda2\": %.6f, \"Jc_theory\": %.6f}\n", db_mod, lam2_mod, Jc_mod);
    fprintf(fp, "  ],\n");
    printf("[IV-C Topo] K8: lam2=%.4f Jc=%.4f | C8: lam2=%.4f Jc=%.4f | 2xK4: lam2=%.4f Jc=%.4f\n",
           lam2_k8, Jc_k8, lam2_c8, Jc_c8, lam2_mod, Jc_mod);

    /* ---- Exp 1: Fiedler Synchronization Threshold Sweep ---- */
    double J_list[9] = {0.00, 0.05, 0.10, 0.15, 0.25, 0.50, 0.80, 1.50, 5.00};
    const char *topo_names[3] = {"complete_K8", "ring_C8", "modular_2xK4"};
    const double *L_ptrs[3] = {L_k8, L_c8, L_mod};
    const double lam2s[3] = {lam2_k8, lam2_c8, lam2_mod};
    const double Jcs[3] = {Jc_k8, Jc_c8, Jc_mod};
    double h8[MAX_N];
    for (int i = 0; i < 8; i++) h8[i] = QFE_H_TILDE;

    int n_topo = 160;
    double k8_unan_050 = 0.0, mod_unan_050 = 0.0, mod_chim_050 = 0.0;
    fprintf(fp, "  \"exp_topology_jc\": [\n");
    int first = 1;
    for (int t = 0; t < 3; t++) {
        for (int j = 0; j < 9; j++) {
            double J = J_list[j];
            int unan_pos, unan_neg, mf_pos, chimera, nans;
            double sync_var, mag_q;
            run_network_ensemble(seed_base, (uint64_t)(10 + t * 20 + j), 8, L_ptrs[t], J, 0.0, 0,
                                 h8, QFE_TAU_U, 0.0, 5360.0, dt, n_topo,
                                 &unan_pos, &unan_neg, &mf_pos, &chimera, &sync_var, NULL, NULL, &mag_q, &nans);
            total_nans += nans;
            double up_r = (double)unan_pos / n_topo;
            double mf_r = (double)mf_pos / n_topo;
            double ch_r = (double)chimera / n_topo;
            double lo, hi;
            wilson_ci95(unan_pos, n_topo, &lo, &hi);
            if (t == 0 && j == 5) k8_unan_050 = up_r;
            if (t == 2 && j == 5) { mod_unan_050 = up_r; mod_chim_050 = ch_r; }

            fprintf(fp, "%s    {\"topology\": \"%s\", \"lambda2\": %.6f, \"Jc\": %.6f, \"J\": %.2f, \"n\": %d, "
                    "\"unan_pos\": %d, \"unan_rate\": %.6f, \"unan_ci_lo\": %.6f, \"unan_ci_hi\": %.6f, "
                    "\"unan_neg\": %d, \"mf_pos\": %d, \"mf_rate\": %.6f, \"chimera\": %d, \"chimera_rate\": %.6f, "
                    "\"sync_var\": %.6f, \"nan_count\": %d}",
                    first ? "" : ",\n", topo_names[t], lam2s[t], Jcs[t], J, n_topo,
                    unan_pos, up_r, lo, hi, unan_neg, mf_pos, mf_r, chimera, ch_r, sync_var, nans);
            first = 0;
            printf("[IV-C %-12s J=%4.2f] unan=%.1f%% mf=%.1f%% chim=%.1f%% var=%.4f\n",
                   topo_names[t], J, 100.0*up_r, 100.0*mf_r, 100.0*ch_r, sync_var);
        }
    }
    fprintf(fp, "\n  ],\n");

    /* ---- Exp 1b: Representative modular_2xK4 spatiotemporal trajectories ---- */
    fprintf(fp, "  \"modular_trajectories\": [\n");
    /* Find one chimera trajectory at J=0.15 */
    uint64_t chim_id = 0;
    for (uint64_t cand = 0; cand < 40; cand++) {
        rng_t rng;
        rng_seed(&rng, seed_base, 900ULL, cand);
        double m[8] = {0}, u[8] = {0}, mn[8], un[8];
        int steps = (int)llround(5360.0 / dt);
        double r_ig_g = r_ig - QFE_G, sm = sqrt(2.0 * QFE_D_DIFF) * sqrt(dt);
        for (int s = 0; s < steps; s++) {
            for (int i = 0; i < 8; i++) {
                double mi = m[i], m2 = mi * mi, coup = 0.0;
                for (int j = 0; j < 8; j++) coup += L_mod[i * 8 + j] * m[j];
                mn[i] = qfe_clamp(mi + (r_ig_g * mi + QFE_A * m2 * mi - QFE_B * m2 * m2 * mi + h8[i] + QFE_G * u[i] - 0.15 * coup) * dt + sm * rng_normal(&rng), QFE_M_BOX);
                un[i] = qfe_clamp(u[i] + ((mi - u[i]) / QFE_TAU_U) * dt, QFE_M_BOX);
            }
            for (int i = 0; i < 8; i++) { m[i] = mn[i]; u[i] = un[i]; }
        }
        int cp = 0, cn = 0;
        for (int i = 0; i < 4; i++) if (m[i] > 0.5) cp++; else if (m[i] < -0.5) cn++;
        int cp2 = 0, cn2 = 0;
        for (int i = 4; i < 8; i++) if (m[i] > 0.5) cp2++; else if (m[i] < -0.5) cn2++;
        if ((cp == 4 && cn2 == 4) || (cn == 4 && cp2 == 4)) { chim_id = cand; break; }
    }
    export_modular_trajectory(fp, seed_base, 900ULL, chim_id, L_mod, 0.15, "chimera_J0.15");
    fprintf(fp, ",\n");
    export_modular_trajectory(fp, seed_base, 901ULL, 0ULL, L_mod, 5.00, "consensus_J5.00");
    fprintf(fp, "\n  ],\n");

    /* ---- Exp 2a: Collective sqrt(N) Scaling on Complete K_N (tau_u=8.0) ---- */
    int N_list[4] = {1, 4, 8, 16};
    int n_sc = 200;
    double fixed_rate_n1 = 0.0, fixed_rate_n16 = 0.0;
    fprintf(fp, "  \"exp_collective_N\": [\n");
    first = 1;
    for (int mode = 0; mode < 2; mode++) {
        const char *mname = (mode == 0) ? "fixed_h_tilde" : "const_h_sys";
        for (int idx = 0; idx < 4; idx++) {
            int N = N_list[idx];
            double L_n[MAX_N * MAX_N];
            build_norm_laplacian(TOPO_COMPLETE, N, L_n, NULL);
            double h_vec[MAX_N];
            double h_val = (mode == 0) ? QFE_H_TILDE : (QFE_H_SYS / sqrt((double)N));
            for (int i = 0; i < N; i++) h_vec[i] = h_val;
            int up, un, mp, ch, nans;
            double sv, mq;
            run_network_ensemble(seed_base, (uint64_t)(200 + mode * 10 + idx), N, L_n, 1.0, 0.0, 0,
                                 h_vec, 8.0, 0.0, 1200.0, dt, n_sc,
                                 &up, &un, &mp, &ch, &sv, NULL, NULL, &mq, &nans);
            total_nans += nans;
            double mf_r = (double)mp / n_sc;
            double lo, hi;
            wilson_ci95(mp, n_sc, &lo, &hi);
            double z_th = (mode == 0) ? (sqrt((double)N) * z0_8) : (sqrt(8.0) * z0_8);
            if (mode == 0 && idx == 0) fixed_rate_n1 = mf_r;
            if (mode == 0 && idx == 3) fixed_rate_n16 = mf_r;
            fprintf(fp, "%s    {\"mode\": \"%s\", \"N\": %d, \"h_i\": %.6f, \"tau_u\": 8.0, \"n\": %d, \"mf_pos\": %d, \"mf_rate\": %.6f, \"ci_lo\": %.6f, \"ci_hi\": %.6f, \"unan_rate\": %.6f, \"z_theory\": %.6f, \"phi_theory\": %.6f, \"nan_count\": %d}",
                    first ? "" : ",\n", mname, N, h_val, n_sc, mp, mf_r, lo, hi, (double)up/n_sc, z_th, norm_cdf(z_th), nans);
            first = 0;
            printf("[IV-C Scale %-13s N=%2d] mf=%.1f%% [%.1f, %.1f] Phi(z_th)=%.1f%%\n",
                   mname, N, 100.0*mf_r, 100.0*lo, 100.0*hi, 100.0*norm_cdf(z_th));
        }
    }
    fprintf(fp, "\n  ],\n");

    /* ---- Exp 2b: Collective theta_u Noise Resilience (K8 vs N=1, tau_u=45) ---- */
    double theta_list[5] = {0.00, 0.05, 0.15, 0.35, 1.00};
    double L_1[1] = {0.0};
    fprintf(fp, "  \"exp_collective_theta\": [\n");
    first = 1;
    for (int nm = 0; nm < 2; nm++) {
        int N = (nm == 0) ? 1 : 8;
        const double *Lp = (nm == 0) ? L_1 : L_k8;
        double h_vec[MAX_N];
        for (int i = 0; i < N; i++) h_vec[i] = QFE_H_TILDE;
        for (int idx = 0; idx < 5; idx++) {
            double th = theta_list[idx];
            int up, un, mp, ch, nans;
            double sv, mq;
            run_network_ensemble(seed_base, (uint64_t)(250 + nm * 10 + idx), N, Lp, (N == 1 ? 0.0 : 1.0), 0.0, 0,
                                 h_vec, QFE_TAU_U, th, 5360.0, dt, n_sc,
                                 &up, &un, &mp, &ch, &sv, NULL, NULL, &mq, &nans);
            total_nans += nans;
            double mf_r = (double)mp / n_sc;
            double lo, hi;
            wilson_ci95(mp, n_sc, &lo, &hi);
            double z_th = sqrt((double)N) * z0_45 / sqrt(1.0 + lam_cool * th);
            fprintf(fp, "%s    {\"N\": %d, \"theta_u\": %.2f, \"n\": %d, \"mf_pos\": %d, \"mf_rate\": %.6f, \"ci_lo\": %.6f, \"ci_hi\": %.6f, \"unan_rate\": %.6f, \"z_theory\": %.6f, \"phi_theory\": %.6f, \"nan_count\": %d}",
                    first ? "" : ",\n", N, th, n_sc, mp, mf_r, lo, hi, (double)up/n_sc, z_th, norm_cdf(z_th), nans);
            first = 0;
            printf("[IV-C Theta N=%d th=%.2f] mf=%.1f%% Phi(z_th)=%.1f%%\n", N, th, 100.0*mf_r, 100.0*norm_cdf(z_th));
        }
    }
    fprintf(fp, "\n  ],\n");

    /* ---- Exp 3: Orthogonal-Fiber Synchronization Entropy Compression (K8) ---- */
    double Jp_list[6] = {0.00, 0.05, 0.15, 0.30, 0.60, 1.20};
    double keff_0 = 0.0, keff_end = 0.0, mi_end = 0.0;
    fprintf(fp, "  \"exp_fiber_sync\": [\n");
    for (int idx = 0; idx < 6; idx++) {
        double Jp = Jp_list[idx];
        int *qbins = (int *)malloc((size_t)(8 * n_sc) * sizeof(int));
        double *mbar = (double *)malloc((size_t)n_sc * sizeof(double));
        int up, un, mp, ch, nans;
        double sv, mq;
        run_network_ensemble(seed_base, (uint64_t)(300 + idx), 8, L_k8, 1.0, Jp, 1,
                             h8, QFE_TAU_U, 0.0, 5360.0, dt, n_sc,
                             &up, &un, &mp, &ch, &sv, mbar, qbins, &mq, &nans);
        total_nans += nans;
        int *bins = (int *)malloc((size_t)n_sc * sizeof(int));
        compute_quantile_bins(mbar, n_sc, 4, bins);
        double h1_sum = 0.0;
        for (int i = 0; i < 8; i++) {
            double hp, hm;
            cond_entropy_binary_mm(qbins + i * n_sc, bins, n_sc, 4, &hp, &hm);
            h1_sum += hm;
        }
        double h1_mean = h1_sum / 8.0;
        double mi_sum = 0.0;
        int npairs = 0;
        for (int i = 0; i < 8; i++) {
            for (int j = i + 1; j < 8; j++) {
                double mp_ij, mm_ij;
                pairwise_mi_binary(qbins + i * n_sc, qbins + j * n_sc, n_sc, &mp_ij, &mm_ij);
                mi_sum += mm_ij;
                npairs++;
            }
        }
        double mi_mean = mi_sum / (double)npairs;

        /* Covariance matrix of spin s_i in {-1, +1} -> K_eff = (sum mu)^2 / sum(mu^2) */
        double s_mean[8] = {0};
        for (int i = 0; i < 8; i++) {
            for (int tr = 0; tr < n_sc; tr++) s_mean[i] += qbins[i * n_sc + tr] ? 1.0 : -1.0;
            s_mean[i] /= (double)n_sc;
        }
        double cov[64] = {0};
        for (int i = 0; i < 8; i++) {
            for (int j = 0; j < 8; j++) {
                double sum = 0.0;
                for (int tr = 0; tr < n_sc; tr++) {
                    double si = (qbins[i * n_sc + tr] ? 1.0 : -1.0) - s_mean[i];
                    double sj = (qbins[j * n_sc + tr] ? 1.0 : -1.0) - s_mean[j];
                    sum += si * sj;
                }
                cov[i * 8 + j] = sum / (double)n_sc;
            }
        }
        double evals[32];
        jacobi_eigen_asc(8, cov, evals);
        double tr1 = 0.0, tr2 = 0.0;
        for (int i = 0; i < 8; i++) {
            double e = evals[i] > 0.0 ? evals[i] : 0.0;
            tr1 += e;
            tr2 += e * e;
        }
        double k_eff = (tr2 > 1e-18) ? (tr1 * tr1 / tr2) : 0.0;
        if (idx == 0) keff_0 = k_eff;
        if (idx == 5) { keff_end = k_eff; mi_end = mi_mean; }

        fprintf(fp, "    {\"J_perp\": %.2f, \"n\": %d, \"h1_mean_mm\": %.6f, \"mi_pair_mm\": %.6f, \"fiber_mag\": %.6f, \"k_eff\": %.6f, \"mf_rate\": %.6f, \"nan_count\": %d}%s\n",
                Jp, n_sc, h1_mean, mi_mean, mq, k_eff, (double)mp/n_sc, nans, (idx < 5 ? "," : ""));
        printf("[IV-C FiberSync Jp=%.2f] H1=%.4f MI_pair=%.4f |M_q|=%.3f K_eff=%.3f\n",
               Jp, h1_mean, mi_mean, mq, k_eff);
        free(qbins); free(mbar); free(bins);
    }
    fprintf(fp, "  ],\n");

    /* ---- Exp 4: Adversarial Minority Perturbation (K8 vs C8, J=0.80) ---- */
    int k_adv_list[5] = {0, 1, 2, 3, 4};
    double k8_adv2 = 0.0, c8_adv2 = 0.0;
    fprintf(fp, "  \"exp_adversarial\": [\n");
    first = 1;
    for (int t = 0; t < 2; t++) {
        const char *tname = (t == 0) ? "complete_K8" : "ring_C8";
        const double *Lp = (t == 0) ? L_k8 : L_c8;
        for (int idx = 0; idx < 5; idx++) {
            int ka = k_adv_list[idx];
            double h_vec[MAX_N];
            for (int i = 0; i < 8; i++) h_vec[i] = (i < ka) ? -QFE_H_TILDE : QFE_H_TILDE;
            int up, un, mp, ch, nans;
            double sv, mq;
            run_network_ensemble(seed_base, (uint64_t)(400 + t * 10 + idx), 8, Lp, 0.80, 0.0, 0,
                                 h_vec, QFE_TAU_U, 0.0, 5360.0, dt, n_topo,
                                 &up, &un, &mp, &ch, &sv, NULL, NULL, &mq, &nans);
            total_nans += nans;
            double up_r = (double)up / n_topo;
            double lo, hi;
            wilson_ci95(up, n_topo, &lo, &hi);
            if (t == 0 && ka == 2) k8_adv2 = up_r;
            if (t == 1 && ka == 2) c8_adv2 = up_r;
            fprintf(fp, "%s    {\"topology\": \"%s\", \"J\": 0.80, \"k_adv\": %d, \"n\": %d, \"unan_pos\": %d, \"unan_rate\": %.6f, \"ci_lo\": %.6f, \"ci_hi\": %.6f, \"unan_neg\": %d, \"mf_rate\": %.6f, \"chimera_rate\": %.6f, \"nan_count\": %d}",
                    first ? "" : ",\n", tname, ka, n_topo, up, up_r, lo, hi, un, (double)mp/n_topo, (double)ch/n_topo, nans);
            first = 0;
            printf("[IV-C Adv %-11s k=%d] unan+=%.1f%% unan-=%.1f%% chim=%.1f%%\n",
                   tname, ka, 100.0*up_r, 100.0*un/n_topo, 100.0*ch/n_topo);
        }
    }
    fprintf(fp, "\n  ],\n");

    /* ---- Preregistered Gates IV-C.0 - IV-C.4 ---- */
    int g0 = (total_nans == 0);
    int g1 = (k8_unan_050 >= 0.90) && ((k8_unan_050 - mod_unan_050) >= 0.30) && (mod_chim_050 > 0.05);
    int g2 = ((fixed_rate_n16 - fixed_rate_n1) >= 0.10) && (fixed_rate_n16 >= 0.95);
    int g3 = (keff_0 > 6.0) && (keff_end < 2.5) && (mi_end > 0.25);
    int g4 = (k8_adv2 >= 0.85) && (k8_adv2 >= c8_adv2);
    int all_pass = g0 && g1 && g2 && g3 && g4;

    fprintf(fp, "  \"gates\": [\n");
    fprintf(fp, "    {\"id\": \"Gate_IVC.0\", \"name\": \"Zero NaN/Inf across all network runs\", \"passed\": %s, \"metric\": \"nans=%d\"},\n", g0?"true":"false", total_nans);
    fprintf(fp, "    {\"id\": \"Gate_IVC.1\", \"name\": \"Fiedler threshold ordering at J=0.50 (K8>=90%%, 2xK4 gap>=30pp, chimera>5%%)\", \"passed\": %s, \"metric\": \"K8=%.1f%%, 2xK4=%.1f%%, chim=%.1f%%\"},\n",
            g1?"true":"false", 100.0*k8_unan_050, 100.0*mod_unan_050, 100.0*mod_chim_050);
    fprintf(fp, "    {\"id\": \"Gate_IVC.2\", \"name\": \"Collective sqrt(N) gain (N=16 - N=1 >= 10pp & N=16 >= 95%%)\", \"passed\": %s, \"metric\": \"N=1: %.1f%% -> N=16: %.1f%%\"},\n",
            g2?"true":"false", 100.0*fixed_rate_n1, 100.0*fixed_rate_n16);
    fprintf(fp, "    {\"id\": \"Gate_IVC.3\", \"name\": \"Fiber-sync entropy compression (K_eff: >6 -> <2.5, MI>0.25)\", \"passed\": %s, \"metric\": \"K_eff %.2f -> %.2f, MI=%.3f\"},\n",
            g3?"true":"false", keff_0, keff_end, mi_end);
    fprintf(fp, "    {\"id\": \"Gate_IVC.4\", \"name\": \"Adversarial minority robustness (k=2: K8>=85%% & >=C8)\", \"passed\": %s, \"metric\": \"K8=%.1f%% vs C8=%.1f%%\"}\n",
            g4?"true":"false", 100.0*k8_adv2, 100.0*c8_adv2);
    fprintf(fp, "  ],\n");
    fprintf(fp, "  \"all_gates_pass\": %s\n", all_pass ? "true" : "false");
    fprintf(fp, "}\n");
    fclose(fp);

    printf("[Stage IV-C] Done. nans=%d all_pass=%s\n", total_nans, all_pass ? "TRUE" : "FALSE");
    return 0;
}
