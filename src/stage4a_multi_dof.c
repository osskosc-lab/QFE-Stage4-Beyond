#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <stdint.h>
#include <omp.h>
#include "qfe_core.h"

/* Stage IV-A: Multi-DOF K-Fiber Orthogonal Manifold
 *   dq_i/dt = (r_perp0 + c_perp m^2) q_i - a_perp q_i^3
 *             - lambda_comp * (sum_{j!=i} q_j^2) * q_i + eps_i * m + sqrt(2 D_perp) xi_i(t)
 * Coupled to frozen Plan B-Snowball (m, u) with theta_u = 0.
 * Strictly L0-L3 operational strata (EXISTING_THEORY_SUFFICIENT). */

#define MAX_K 8

static void run_k_fiber_ensemble(
    uint64_t seed_base, uint64_t stream_id,
    int K, int n, double T_ig, double T_latch, double dt,
    double lambda_comp, const double *eps_vec,
    double *out_omega, int *out_qbin /* K * n */, double *out_qvals /* K * n or NULL */,
    int *out_pos_m, int *out_latch_ok,
    double *out_pr_mean, double *out_active_mean, double *out_absq_mean,
    int *out_nans)
{
    const double r_ig = qfe_r_eff(2.0);
    const double r_ig_g = r_ig - QFE_G;
    const double r_sv_g = QFE_R0 - QFE_G;
    const double sqrt_dt = sqrt(dt);
    const double sigma_m = sqrt(2.0 * QFE_D_DIFF);
    const double sigma_p = sqrt(2.0 * QFE_D_PERP);
    const int steps_ig = (int)llround(T_ig / dt);
    const int steps_lt = (int)llround(T_latch / dt);

    int pos_m = 0, latch_ok = 0, nans = 0;
    double pr_sum = 0.0, active_sum = 0.0, absq_sum = 0.0;

    #pragma omp parallel for schedule(static) reduction(+:pos_m,latch_ok,nans,pr_sum,active_sum,absq_sum)
    for (int i = 0; i < n; i++) {
        rng_t rng;
        rng_seed(&rng, seed_base, stream_id, (uint64_t)i);
        double m = 0.0, u = 0.0;
        double q[MAX_K] = {0.0};
        double q_next[MAX_K];

        for (int s = 0; s < steps_ig; s++) {
            double m2 = m * m;
            double dm = (r_ig_g * m + QFE_A * m2 * m - QFE_B * m2 * m2 * m + QFE_H_TILDE + QFE_G * u) * dt
                        + sigma_m * sqrt_dt * rng_normal(&rng);
            double du = ((m - u) / QFE_TAU_U) * dt;
            double r_p = QFE_R_PERP0 + QFE_C_PERP * m2;
            double sum_q2 = 0.0;
            for (int k = 0; k < K; k++) sum_q2 += q[k] * q[k];
            for (int k = 0; k < K; k++) {
                double qk = q[k];
                double qk2 = qk * qk;
                double comp = (lambda_comp > 0.0) ? lambda_comp * (sum_q2 - qk2) * qk : 0.0;
                double dq = (r_p * qk - QFE_A_PERP * qk2 * qk - comp + eps_vec[k] * m) * dt
                            + sigma_p * sqrt_dt * rng_normal(&rng);
                q_next[k] = qfe_clamp(qk + dq, QFE_M_PERP);
            }
            m = qfe_clamp(m + dm, QFE_M_BOX);
            u = qfe_clamp(u + du, QFE_M_BOX);
            for (int k = 0; k < K; k++) q[k] = q_next[k];
        }

        int bad = (!isfinite(m) || !isfinite(u));
        double sum_q2 = 0.0, sum_q4 = 0.0, sum_absq = 0.0;
        int act = 0;
        for (int k = 0; k < K; k++) {
            if (!isfinite(q[k])) bad = 1;
            double qk = q[k];
            double q2 = qk * qk;
            sum_q2 += q2;
            sum_q4 += q2 * q2;
            sum_absq += fabs(qk);
            if (fabs(qk) > 0.35) act++;
            out_qbin[k * n + i] = (qk > 0.0) ? 1 : 0;
            if (out_qvals) out_qvals[k * n + i] = qk;
        }
        if (bad) nans++;
        out_omega[i] = m;
        if (m > 0.5) pos_m++;
        pr_sum += (sum_q4 > 1e-18) ? (sum_q2 * sum_q2 / sum_q4) : 0.0;
        active_sum += (double)act;
        absq_sum += sum_absq / (double)K;

        if (steps_lt > 0) {
            for (int s = 0; s < steps_lt; s++) {
                double m2 = m * m;
                double dm = (r_sv_g * m + QFE_A * m2 * m - QFE_B * m2 * m2 * m + QFE_H_TILDE + QFE_G * u) * dt
                            + sigma_m * sqrt_dt * rng_normal(&rng);
                double du = ((m - u) / QFE_TAU_U) * dt;
                m = qfe_clamp(m + dm, QFE_M_BOX);
                u = qfe_clamp(u + du, QFE_M_BOX);
            }
            if (m > 0.5) latch_ok++;
        }
    }

    *out_pos_m = pos_m;
    *out_latch_ok = latch_ok;
    *out_pr_mean = pr_sum / (double)n;
    *out_active_mean = active_sum / (double)n;
    *out_absq_mean = absq_sum / (double)n;
    *out_nans = nans;
}

static void boot_marginal_sum_mm(int K, int n, int B, const int *qbins, const int *bins,
                                 int n_boot, rng_t *rng, double *lo5, double *ucl95) {
    double *boots = (double *)malloc((size_t)n_boot * sizeof(double));
    for (int rep = 0; rep < n_boot; rep++) {
        double hsum = 0.0;
        int nb[32] = {0};
        int c1[MAX_K][32] = {{0}};
        for (int i = 0; i < n; i++) {
            int idx = (int)(rng_next_u64(rng) % (uint64_t)n);
            int b = bins[idx];
            nb[b]++;
            for (int k = 0; k < K; k++) {
                if (qbins[k * n + idx]) c1[k][b]++;
            }
        }
        for (int k = 0; k < K; k++) {
            for (int b = 0; b < B; b++) {
                if (nb[b] > 0) {
                    double hb = binary_entropy_from_counts(c1[k][b], nb[b]);
                    hsum += ((double)nb[b] / (double)n) * (hb + 1.0 / (2.0 * (double)nb[b]));
                }
            }
        }
        boots[rep] = hsum;
    }
    qsort(boots, (size_t)n_boot, sizeof(double), qfe_cmp_double);
    *lo5 = qfe_sorted_percentile(boots, n_boot, 0.05);
    *ucl95 = qfe_sorted_percentile(boots, n_boot, 0.95);
    free(boots);
}

static double flip_barrier_theory(int K, double r_perp, double a_perp, double lam) {
    if (lam >= a_perp || r_perp <= 0.0) return 0.0;
    double d1 = a_perp + (double)(K - 1) * lam;
    double d2 = a_perp + (double)(K - 2) * lam;
    return (r_perp * r_perp * (a_perp - lam)) / (4.0 * d1 * d2);
}

int main(void) {
    const uint64_t seed_base = 2026123001ULL;
    const double dt = 0.01;
    const int n = 200;
    const int B = 4;
    const double r_ig = qfe_r_eff(2.0);
    const double m_ig_star = qfe_solve_m_star(r_ig);
    const double r_perp_ig = QFE_R_PERP0 + QFE_C_PERP * m_ig_star * m_ig_star;
    int total_nans = 0;

    FILE *fp = fopen("../results/stage4a_multi_dof.json", "w");
    if (!fp) { perror("fopen stage4a_multi_dof.json"); return 1; }

    fprintf(fp, "{\n");
    fprintf(fp, "  \"stage\": \"Stage IV-A (Multi-DOF K-Fiber Orthogonal Manifold)\",\n");
    fprintf(fp, "  \"epistemic_scope\": \"L0-L3\",\n");
    fprintf(fp, "  \"two_ledger_tag\": \"EXISTING_THEORY_SUFFICIENT\",\n");
    fprintf(fp, "  \"seed_base\": %llu,\n", (unsigned long long)seed_base);
    fprintf(fp, "  \"dt\": %.4f,\n", dt);
    fprintf(fp, "  \"n\": %d,\n", n);
    fprintf(fp, "  \"r_perp_ig\": %.6f,\n", r_perp_ig);

    /* ---- Exp 1: Extensive Scaling & Joint MM Curse ---- */
    int K_list[4] = {1, 2, 4, 8};
    double marg_mm_k[4] = {0}, marg_ucl_k[4] = {0}, joint_plug_k[4] = {0};
    double rate_k[4] = {0};
    fprintf(fp, "  \"exp_k_scaling\": [\n");
    for (int idx = 0; idx < 4; idx++) {
        int K = K_list[idx];
        double eps_zero[MAX_K] = {0};
        double *omega = (double *)malloc((size_t)n * sizeof(double));
        int *qbins = (int *)malloc((size_t)(K * n) * sizeof(int));
        int pos_m, latch_ok, nans;
        double pr_mean, act_mean, absq_mean;
        run_k_fiber_ensemble(seed_base, (uint64_t)(10 + idx), K, n, 5360.0, 1000.0, dt,
                             0.0, eps_zero, omega, qbins, NULL, &pos_m, &latch_ok,
                             &pr_mean, &act_mean, &absq_mean, &nans);
        total_nans += nans;

        int *bins = (int *)malloc((size_t)n * sizeof(int));
        compute_quantile_bins(omega, n, B, bins);

        double marg_plug = 0.0, marg_mm = 0.0;
        for (int k = 0; k < K; k++) {
            double hp, hm;
            cond_entropy_binary_mm(qbins + k * n, bins, n, B, &hp, &hm);
            marg_plug += hp;
            marg_mm += hm;
        }
        double lo5, ucl95;
        rng_t brng;
        rng_seed(&brng, seed_base, (uint64_t)(50 + idx), 0);
        boot_marginal_sum_mm(K, n, B, qbins, bins, 2000, &brng, &lo5, &ucl95);

        double max_mi_plug = 0.0, max_mi_mm = 0.0, sum_mi_plug = 0.0;
        int npairs = 0;
        for (int i = 0; i < K; i++) {
            for (int j = i + 1; j < K; j++) {
                double mp, mm;
                pairwise_mi_binary(qbins + i * n, qbins + j * n, n, &mp, &mm);
                if (mp > max_mi_plug) max_mi_plug = mp;
                if (mm > max_mi_mm) max_mi_mm = mm;
                sum_mi_plug += mp;
                npairs++;
            }
        }
        double mean_mi_plug = npairs > 0 ? sum_mi_plug / npairs : 0.0;

        uint32_t *states = (uint32_t *)calloc((size_t)n, sizeof(uint32_t));
        for (int i = 0; i < n; i++) {
            uint32_t code = 0;
            for (int k = 0; k < K; k++) {
                if (qbins[k * n + i]) code |= (1u << k);
            }
            states[i] = code;
        }
        int uniq_states = 0;
        double h_joint_plug = cond_entropy_joint_plug(states, bins, n, B, &uniq_states);
        int num_states = 1 << K;
        double h_theory = K * M_LN2;
        double h_mm_bias_pred = h_theory - (double)(B * (num_states - 1)) / (2.0 * (double)n);
        double ci_lo, ci_hi;
        wilson_ci95(pos_m, n, &ci_lo, &ci_hi);

        marg_mm_k[idx] = marg_mm;
        marg_ucl_k[idx] = ucl95;
        joint_plug_k[idx] = h_joint_plug;
        rate_k[idx] = (double)pos_m / (double)n;

        fprintf(fp, "    {\"K\": %d, \"num_states\": %d, \"pos_m\": %d, \"rate_m\": %.6f, \"ci_lo\": %.6f, \"ci_hi\": %.6f, \"latch_ok\": %d, \"latch_rate\": %.6f, "
                "\"h_theory\": %.6f, \"marg_sum_plug\": %.6f, \"marg_sum_mm\": %.6f, \"marg_boot_lo5\": %.6f, \"marg_boot_ucl95\": %.6f, "
                "\"joint_plug\": %.6f, \"joint_mm_bias_pred\": %.6f, \"uniq_states\": %d, \"max_mi_plug\": %.6f, \"max_mi_mm\": %.6f, \"mean_mi_plug\": %.6f, "
                "\"pr_mean\": %.6f, \"absq_mean\": %.6f, \"nan_count\": %d}%s\n",
                K, num_states, pos_m, (double)pos_m/n, ci_lo, ci_hi, latch_ok, (double)latch_ok/n,
                h_theory, marg_plug, marg_mm, lo5, ucl95,
                h_joint_plug, h_mm_bias_pred, uniq_states, max_mi_plug, max_mi_mm, mean_mi_plug,
                pr_mean, absq_mean, nans, (idx < 3 ? "," : ""));

        printf("[IV-A K-scaling] K=%d rate=%.1f%% latch=%.1f%% marg_MM=%.4f (UCL=%.4f vs %.4f) joint_plug=%.4f uniq=%d/%d maxMI=%.4f\n",
               K, 100.0*pos_m/n, 100.0*latch_ok/n, marg_mm, ucl95, h_theory, h_joint_plug, uniq_states, num_states, max_mi_plug);
        free(omega); free(qbins); free(bins); free(states);
    }
    fprintf(fp, "  ],\n");

    /* ---- Exp 2: Hypercubic-to-WTA Competition Sweep (K=4) ---- */
    double lam_list[9] = {0.00, 0.25, 0.50, 0.75, 0.90, 1.00, 1.25, 1.60, 2.00};
    double pr_lam[9] = {0};
    fprintf(fp, "  \"exp_competition\": [\n");
    for (int idx = 0; idx < 9; idx++) {
        double lam = lam_list[idx];
        int K = 4;
        double eps_zero[MAX_K] = {0};
        double *omega = (double *)malloc((size_t)n * sizeof(double));
        int *qbins = (int *)malloc((size_t)(K * n) * sizeof(int));
        int pos_m, latch_ok, nans;
        double pr_mean, act_mean, absq_mean;
        run_k_fiber_ensemble(seed_base, (uint64_t)(100 + idx), K, n, 5360.0, 0.0, dt,
                             lam, eps_zero, omega, qbins, NULL, &pos_m, &latch_ok,
                             &pr_mean, &act_mean, &absq_mean, &nans);
        total_nans += nans;
        int *bins = (int *)malloc((size_t)n * sizeof(int));
        compute_quantile_bins(omega, n, B, bins);
        double marg_mm = 0.0;
        for (int k = 0; k < K; k++) {
            double hp, hm;
            cond_entropy_binary_mm(qbins + k * n, bins, n, B, &hp, &hm);
            marg_mm += hm;
        }
        double dv_flip = flip_barrier_theory(K, r_perp_ig, QFE_A_PERP, lam);
        double pr_theory = (lam < QFE_A_PERP - 1e-6) ? 4.0 : ((fabs(lam - QFE_A_PERP) < 1e-6) ? 2.0 : 1.0);
        pr_lam[idx] = pr_mean;
        fprintf(fp, "    {\"lambda_comp\": %.2f, \"dv_flip_theory\": %.6f, \"pr_theory\": %.2f, \"pr_emp\": %.6f, \"active_mean\": %.6f, \"absq_mean\": %.6f, \"marg_sum_mm\": %.6f, \"pos_m\": %d, \"nan_count\": %d}%s\n",
                lam, dv_flip, pr_theory, pr_mean, act_mean, absq_mean, marg_mm, pos_m, nans, (idx < 8 ? "," : ""));
        printf("[IV-A Comp K=4] lam=%.2f dV_flip=%.4f PR=%.3f (th=%.1f) active=%.2f |q|=%.3f margMM=%.4f\n",
               lam, dv_flip, pr_mean, pr_theory, act_mean, absq_mean, marg_mm);
        free(omega); free(qbins); free(bins);
    }
    fprintf(fp, "  ],\n");

    /* ---- Exp 2b: 2D (q1, q2) Phase Portrait Samples (K=2) ---- */
    double lam2_list[3] = {0.0, 1.0, 1.8};
    fprintf(fp, "  \"exp_k2_portraits\": [\n");
    for (int idx = 0; idx < 3; idx++) {
        double lam = lam2_list[idx];
        int K = 2;
        double eps_zero[MAX_K] = {0};
        double *omega = (double *)malloc((size_t)n * sizeof(double));
        int *qbins = (int *)malloc((size_t)(K * n) * sizeof(int));
        double *qvals = (double *)malloc((size_t)(K * n) * sizeof(double));
        int pos_m, latch_ok, nans;
        double pr_mean, act_mean, absq_mean;
        run_k_fiber_ensemble(seed_base, (uint64_t)(150 + idx), K, n, 5360.0, 0.0, dt,
                             lam, eps_zero, omega, qbins, qvals, &pos_m, &latch_ok,
                             &pr_mean, &act_mean, &absq_mean, &nans);
        total_nans += nans;
        fprintf(fp, "    {\"lambda_comp\": %.2f, \"pr_emp\": %.4f, \"points\": [", lam, pr_mean);
        for (int i = 0; i < n; i++) {
            fprintf(fp, "[%.3f,%.3f]%s", qvals[i], qvals[n + i], (i < n - 1 ? "," : ""));
        }
        fprintf(fp, "]}%s\n", (idx < 2 ? "," : ""));
        free(omega); free(qbins); free(qvals);
    }
    fprintf(fp, "  ],\n");

    /* ---- Exp 3: Leakage Dilution Modes (K=4) ---- */
    double eps_tot_list[5] = {0.000, 0.015, 0.030, 0.060, 0.120};
    const char *mode_names[3] = {"uniform_per_fiber", "l2_budget_distributed", "concentrated_single"};
    double h_unif_030 = 0.0, h_l2_030 = 0.0;
    fprintf(fp, "  \"exp_leakage_modes\": [\n");
    int first = 1;
    for (int m_idx = 0; m_idx < 3; m_idx++) {
        for (int e_idx = 0; e_idx < 5; e_idx++) {
            double etot = eps_tot_list[e_idx];
            double eps_vec[MAX_K] = {0};
            if (m_idx == 0) {
                for (int k = 0; k < 4; k++) eps_vec[k] = etot;
            } else if (m_idx == 1) {
                for (int k = 0; k < 4; k++) eps_vec[k] = etot / 2.0; /* / sqrt(4) */
            } else {
                eps_vec[0] = etot;
            }
            double *omega = (double *)malloc((size_t)n * sizeof(double));
            int *qbins = (int *)malloc((size_t)(4 * n) * sizeof(int));
            int pos_m, latch_ok, nans;
            double pr_mean, act_mean, absq_mean;
            run_k_fiber_ensemble(seed_base, (uint64_t)(200 + m_idx * 10 + e_idx), 4, n, 5360.0, 0.0, dt,
                                 0.0, eps_vec, omega, qbins, NULL, &pos_m, &latch_ok,
                                 &pr_mean, &act_mean, &absq_mean, &nans);
            total_nans += nans;
            int *bins = (int *)malloc((size_t)n * sizeof(int));
            compute_quantile_bins(omega, n, B, bins);
            double marg_mm = 0.0, h_fp_sum = 0.0, l_qf12_sum = 0.0;
            double h_f0 = 0.0;
            for (int k = 0; k < 4; k++) {
                double hp, hm;
                cond_entropy_binary_mm(qbins + k * n, bins, n, B, &hp, &hm);
                if (k == 0) h_f0 = hm;
                marg_mm += hm;
                h_fp_sum += fp_binary_entropy_1d(r_perp_ig, QFE_A_PERP, eps_vec[k] * m_ig_star, QFE_D_PERP, QFE_M_PERP);
                l_qf12_sum += qfe_qf12_bound(eps_vec[k], m_ig_star);
            }
            if (e_idx == 2 && m_idx == 0) h_unif_030 = marg_mm;
            if (e_idx == 2 && m_idx == 1) h_l2_030 = marg_mm;

            fprintf(fp, "%s    {\"mode\": \"%s\", \"eps_tot\": %.3f, \"eps_fiber0\": %.4f, \"marg_sum_mm\": %.6f, \"fiber0_mm\": %.6f, \"h_fp_sum\": %.6f, \"l_qf12_sum\": %.6f, \"pos_m\": %d, \"nan_count\": %d}",
                    first ? "" : ",\n", mode_names[m_idx], etot, eps_vec[0], marg_mm, h_f0, h_fp_sum, l_qf12_sum, pos_m, nans);
            first = 0;
            printf("[IV-A Leak %-21s] eps_tot=%.3f margMM=%.4f h_FP=%.4f L_QF12=%.4f\n",
                   mode_names[m_idx], etot, marg_mm, h_fp_sum, l_qf12_sum);
            free(omega); free(qbins); free(bins);
        }
    }
    fprintf(fp, "\n  ],\n");

    /* ---- Preregistered Gates IV-A.0 - IV-A.4 ---- */
    int g0 = (total_nans == 0);
    int g1 = 1;
    for (int idx = 0; idx < 4; idx++) {
        if (marg_ucl_k[idx] < K_list[idx] * M_LN2 || rate_k[idx] < 0.95) g1 = 0;
    }
    int g2 = (joint_plug_k[3] / (8.0 * M_LN2) < 0.75) && (marg_mm_k[3] / (8.0 * M_LN2) >= 0.95);
    int g3 = (pr_lam[0] > 3.2) && (pr_lam[8] < 1.6) && ((pr_lam[0] - pr_lam[8]) > 1.5);
    int g4 = (h_l2_030 - h_unif_030) > 0.4;
    int all_pass = g0 && g1 && g2 && g3 && g4;

    fprintf(fp, "  \"gates\": [\n");
    fprintf(fp, "    {\"id\": \"Gate_IVA.0\", \"name\": \"Zero NaN/Inf across all K-fiber runs\", \"passed\": %s, \"metric\": \"nans=%d\"},\n", g0 ? "true":"false", total_nans);
    fprintf(fp, "    {\"id\": \"Gate_IVA.1\", \"name\": \"Extensive depth UCL>=K*ln2 & macro>=95%% for K=1,2,4,8\", \"passed\": %s, \"metric\": \"K=8 UCL=%.4f (th=%.4f), min_rate=%.1f%%\"},\n",
            g1 ? "true":"false", marg_ucl_k[3], 8.0*M_LN2, 100.0*fmin(fmin(rate_k[0], rate_k[1]), fmin(rate_k[2], rate_k[3])));
    fprintf(fp, "    {\"id\": \"Gate_IVA.2\", \"name\": \"Joint 2^8 MM curse (<75%%) vs marginal MM (>=95%%)\", \"passed\": %s, \"metric\": \"joint=%.1f%%, marg=%.1f%%\"},\n",
            g2 ? "true":"false", 100.0*joint_plug_k[3]/(8.0*M_LN2), 100.0*marg_mm_k[3]/(8.0*M_LN2));
    fprintf(fp, "    {\"id\": \"Gate_IVA.3\", \"name\": \"Hypercubic-to-WTA transition (PR>3.2 to <1.6)\", \"passed\": %s, \"metric\": \"PR(0)=%.3f -> PR(2.0)=%.3f\"},\n",
            g3 ? "true":"false", pr_lam[0], pr_lam[8]);
    fprintf(fp, "    {\"id\": \"Gate_IVA.4\", \"name\": \"L2 leakage dilution gain > 0.4 nats at eps_tot=0.030\", \"passed\": %s, \"metric\": \"L2=%.4f vs unif=%.4f (diff=+%.4f)\"}\n",
            g4 ? "true":"false", h_l2_030, h_unif_030, h_l2_030 - h_unif_030);
    fprintf(fp, "  ],\n");
    fprintf(fp, "  \"all_gates_pass\": %s\n", all_pass ? "true" : "false");
    fprintf(fp, "}\n");
    fclose(fp);

    printf("[Stage IV-A] Done. nans=%d all_pass=%s\n", total_nans, all_pass ? "TRUE" : "FALSE");
    return 0;
}
