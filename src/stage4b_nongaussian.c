#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <stdint.h>
#include <omp.h>
#include "qfe_core.h"

/* Stage IV-B: Non-Gaussian Noise Extension
 *   1) Symmetric Levy alpha-stable flights in Snowball (alpha in [1.2, 2.0])
 *   2) Memory-time scaling exponent test (1 - 1/alpha)
 *   3) Variance-matched compound-Poisson jump-diffusion (CLT ignition vs latch fracture)
 *   4) Non-Gaussian (alpha=1.6) orthogonal fiber water-depth & leakage audit
 * Strictly L0-L3 operational strata (EXISTING_THEORY_SUFFICIENT). */

static double levy_z_alpha(double h_tilde, double gamma_a, double alpha, double r_ig, double g, double tau_u) {
    return (h_tilde / gamma_a) * pow(alpha, 1.0 / alpha)
           * pow(r_ig, 1.0 / alpha - 1.0)
           * pow((g - r_ig) * tau_u, 1.0 - 1.0 / alpha);
}

static void run_levy_snowball(
    uint64_t seed_base, uint64_t stream_id,
    double alpha, double h_tilde, double tau_u, double T_sim, double dt, int n,
    int *out_pos, int *out_neg, int *out_mid, double *out_h_sign, int *out_nans)
{
    const double r_ig = qfe_r_eff(2.0);
    const double r_ig_g = r_ig - QFE_G;
    const double gamma_a = sqrt(QFE_D_DIFF);
    const double dt_inv_a = pow(dt, 1.0 / alpha);
    const int steps = (int)llround(T_sim / dt);

    int pos = 0, neg = 0, mid = 0, nans = 0;
    int *signs = (int *)malloc((size_t)n * sizeof(int));

    #pragma omp parallel for schedule(static) reduction(+:pos,neg,mid,nans)
    for (int i = 0; i < n; i++) {
        rng_t rng;
        rng_seed(&rng, seed_base, stream_id, (uint64_t)i);
        double m = 0.0, u = 0.0;
        for (int s = 0; s < steps; s++) {
            double m2 = m * m;
            double noise = gamma_a * dt_inv_a * rng_stable(&rng, alpha);
            double dm = (r_ig_g * m + QFE_A * m2 * m - QFE_B * m2 * m2 * m + h_tilde + QFE_G * u) * dt + noise;
            double du = ((m - u) / tau_u) * dt;
            m = qfe_clamp(m + dm, QFE_M_BOX);
            u = qfe_clamp(u + du, QFE_M_BOX);
        }
        if (!isfinite(m) || !isfinite(u)) nans++;
        if (m > 0.5) { pos++; signs[i] = 1; }
        else if (m < -0.5) { neg++; signs[i] = 0; }
        else { mid++; signs[i] = (m >= 0.0) ? 1 : 0; }
    }
    *out_pos = pos; *out_neg = neg; *out_mid = mid; *out_nans = nans;
    *out_h_sign = marginal_entropy_binary(signs, n);
    free(signs);
}

static void run_jump_diff_arm(
    uint64_t seed_base, uint64_t stream_id,
    double eta_j, double lam_j, double dt, int n,
    int *out_ig_pos, int *out_latch_end_ok, int *out_latch_never_exit,
    double *out_mean_fet, double *out_mean_jumps_latch, int *out_nans)
{
    const double r_ig = qfe_r_eff(2.0);
    const double r_ig_g = r_ig - QFE_G;
    const double r_sv_g = QFE_R0 - QFE_G;
    const double m_sv = qfe_solve_m_star(QFE_R0);
    const double D_c = (1.0 - eta_j) * QFE_D_DIFF;
    const double sigma_c = sqrt(2.0 * D_c * dt);
    const double sigma_j = (eta_j > 0.0 && lam_j > 0.0) ? sqrt(2.0 * eta_j * QFE_D_DIFF / lam_j) : 0.0;
    const double lam_dt = lam_j * dt;
    const int steps_ig = (int)llround(5360.0 / dt);
    const int steps_lt = (int)llround(2000.0 / dt);

    int ig_pos = 0, end_ok = 0, never_exit = 0, nans = 0;
    double fet_sum = 0.0, jumps_sum = 0.0;

    #pragma omp parallel for schedule(static) reduction(+:ig_pos,end_ok,never_exit,nans,fet_sum,jumps_sum)
    for (int i = 0; i < n; i++) {
        rng_t rng;
        rng_seed(&rng, seed_base, stream_id, (uint64_t)i);

        /* (i) Post-washout ignition */
        double m = 0.0, u = 0.0;
        for (int s = 0; s < steps_ig; s++) {
            double m2 = m * m;
            double noise = sigma_c * rng_normal(&rng);
            if (lam_dt > 0.0) {
                int nj = rng_poisson(&rng, lam_dt);
                for (int j = 0; j < nj; j++) noise += sigma_j * rng_normal(&rng);
            }
            double dm = (r_ig_g * m + QFE_A * m2 * m - QFE_B * m2 * m2 * m + QFE_H_TILDE + QFE_G * u) * dt + noise;
            double du = ((m - u) / QFE_TAU_U) * dt;
            m = qfe_clamp(m + dm, QFE_M_BOX);
            u = qfe_clamp(u + du, QFE_M_BOX);
        }
        if (!isfinite(m) || !isfinite(u)) nans++;
        if (m > 0.5) ig_pos++;

        /* (ii) Post-sever metastable latch survival */
        m = m_sv; u = m_sv;
        int exited = 0;
        double fet = 2000.0;
        int nj_tot = 0;
        for (int s = 0; s < steps_lt; s++) {
            double m2 = m * m;
            double noise = sigma_c * rng_normal(&rng);
            if (lam_dt > 0.0) {
                int nj = rng_poisson(&rng, lam_dt);
                nj_tot += nj;
                for (int j = 0; j < nj; j++) noise += sigma_j * rng_normal(&rng);
            }
            double dm = (r_sv_g * m + QFE_A * m2 * m - QFE_B * m2 * m2 * m + QFE_H_TILDE + QFE_G * u) * dt + noise;
            double du = ((m - u) / QFE_TAU_U) * dt;
            m = qfe_clamp(m + dm, QFE_M_BOX);
            u = qfe_clamp(u + du, QFE_M_BOX);
            if (!exited && m < 0.5) {
                exited = 1;
                fet = (double)(s + 1) * dt;
            }
        }
        if (!isfinite(m) || !isfinite(u)) nans++;
        if (m > 0.5) end_ok++;
        if (!exited) never_exit++;
        fet_sum += fet;
        jumps_sum += (double)nj_tot;
    }

    *out_ig_pos = ig_pos;
    *out_latch_end_ok = end_ok;
    *out_latch_never_exit = never_exit;
    *out_mean_fet = fet_sum / (double)n;
    *out_mean_jumps_latch = jumps_sum / (double)n;
    *out_nans = nans;
}

int main(void) {
    const uint64_t seed_base = 2026123002ULL;
    const double dt = 0.01;
    const double r_ig = qfe_r_eff(2.0);
    const double m_ig_star = qfe_solve_m_star(r_ig);
    const double r_perp_ig = QFE_R_PERP0 + QFE_C_PERP * m_ig_star * m_ig_star;
    const double gamma_m = sqrt(QFE_D_DIFF);
    const double gamma_p = sqrt(QFE_D_PERP);
    int total_nans = 0;

    FILE *fp = fopen("../results/stage4b_nongaussian.json", "w");
    if (!fp) { perror("fopen stage4b_nongaussian.json"); return 1; }
    fprintf(fp, "{\n");
    fprintf(fp, "  \"stage\": \"Stage IV-B (Non-Gaussian Noise: Levy Flights & Jump-Diffusion)\",\n");
    fprintf(fp, "  \"epistemic_scope\": \"L0-L3\",\n");
    fprintf(fp, "  \"two_ledger_tag\": \"EXISTING_THEORY_SUFFICIENT\",\n");
    fprintf(fp, "  \"seed_base\": %llu,\n", (unsigned long long)seed_base);
    fprintf(fp, "  \"dt\": %.4f,\n", dt);

    /* ---- Exp 1: Levy alpha-stable sweep ---- */
    double alpha_list[8] = {2.0, 1.9, 1.8, 1.7, 1.6, 1.5, 1.4, 1.2};
    int n_a = 250;
    double p_emp_a[8] = {0}, sq_err_sum = 0.0;
    fprintf(fp, "  \"exp_levy_alpha\": [\n");
    for (int idx = 0; idx < 8; idx++) {
        double alpha = alpha_list[idx];
        int pos, neg, mid, nans;
        double h_sign;
        run_levy_snowball(seed_base, (uint64_t)(10 + idx), alpha, QFE_H_TILDE, QFE_TAU_U, 5360.0, dt, n_a,
                          &pos, &neg, &mid, &h_sign, &nans);
        total_nans += nans;
        double rate = (double)pos / (double)n_a;
        double ci_lo, ci_hi;
        wilson_ci95(pos, n_a, &ci_lo, &ci_hi);
        double za = levy_z_alpha(QFE_H_TILDE, gamma_m, alpha, r_ig, QFE_G, QFE_TAU_U);
        double f_lin = stable_cdf(za, alpha);
        double f_ren = stable_cdf(0.90 * za, alpha);
        p_emp_a[idx] = rate;
        sq_err_sum += (rate - f_lin) * (rate - f_lin);
        fprintf(fp, "    {\"alpha\": %.2f, \"n\": %d, \"pos\": %d, \"neg\": %d, \"mid\": %d, \"rate\": %.6f, \"ci_lo\": %.6f, \"ci_hi\": %.6f, "
                "\"z_alpha\": %.6f, \"f_theory_lin\": %.6f, \"f_theory_renorm\": %.6f, \"h_sign\": %.6f, \"nan_count\": %d}%s\n",
                alpha, n_a, pos, neg, mid, rate, ci_lo, ci_hi, za, f_lin, f_ren, h_sign, nans, (idx < 7 ? "," : ""));
        printf("[IV-B Levy alpha=%.2f] %3d/%d (%.1f%% [%.1f, %.1f]) z_a=%.3f F_lin=%.1f%% F_ren=%.1f%%\n",
               alpha, pos, n_a, 100.0*rate, 100.0*ci_lo, 100.0*ci_hi, za, 100.0*f_lin, 100.0*f_ren);
    }
    double levy_rmse = sqrt(sq_err_sum / 8.0);
    fprintf(fp, "  ],\n");

    /* ---- Exp 1b: Symmetric Null Controls ---- */
    double null_alphas[3] = {2.0, 1.6, 1.2};
    int null_ok = 1;
    fprintf(fp, "  \"exp_levy_nulls\": [\n");
    for (int idx = 0; idx < 3; idx++) {
        double alpha = null_alphas[idx];
        int pos, neg, mid, nans;
        double h_sign;
        run_levy_snowball(seed_base, (uint64_t)(50 + idx), alpha, 0.0, QFE_TAU_U, 5360.0, dt, 200,
                          &pos, &neg, &mid, &h_sign, &nans);
        total_nans += nans;
        double pval = binom_pvalue_two_sided(pos, 200);
        if (pval <= 0.01) null_ok = 0;
        double ci_lo, ci_hi;
        wilson_ci95(pos, 200, &ci_lo, &ci_hi);
        fprintf(fp, "    {\"alpha\": %.2f, \"n\": 200, \"pos\": %d, \"neg\": %d, \"mid\": %d, \"rate\": %.6f, \"ci_lo\": %.6f, \"ci_hi\": %.6f, \"p_binom\": %.6f, \"h_sign\": %.6f, \"nan_count\": %d}%s\n",
                alpha, pos, neg, mid, (double)pos/200.0, ci_lo, ci_hi, pval, h_sign, nans, (idx < 2 ? "," : ""));
        printf("[IV-B Null alpha=%.2f] %3d/200 (%.1f%%) p=%.4f\n", alpha, pos, 100.0*pos/200.0, pval);
    }
    fprintf(fp, "  ],\n");

    /* ---- Exp 2: Memory-Time Scaling Exponent Test ---- */
    double tau_alphas[3] = {2.0, 1.5, 1.2};
    double tau_list[4] = {5.0, 15.0, 45.0, 90.0};
    int n_t = 200;
    fprintf(fp, "  \"exp_levy_tau\": [\n");
    int first = 1;
    for (int ia = 0; ia < 3; ia++) {
        double alpha = tau_alphas[ia];
        for (int it = 0; it < 4; it++) {
            double tau_u = tau_list[it];
            double T_sim = fmax(600.0, 120.0 * tau_u);
            int pos, neg, mid, nans;
            double h_sign;
            run_levy_snowball(seed_base, (uint64_t)(100 + ia * 10 + it), alpha, QFE_H_TILDE, tau_u, T_sim, dt, n_t,
                              &pos, &neg, &mid, &h_sign, &nans);
            total_nans += nans;
            double rate = (double)pos / (double)n_t;
            double ci_lo, ci_hi;
            wilson_ci95(pos, n_t, &ci_lo, &ci_hi);
            double za = levy_z_alpha(QFE_H_TILDE, gamma_m, alpha, r_ig, QFE_G, tau_u);
            double f_lin = stable_cdf(za, alpha);
            double f_ren = stable_cdf(0.90 * za, alpha);
            fprintf(fp, "%s    {\"alpha\": %.2f, \"tau_u\": %.1f, \"T_sim\": %.1f, \"exponent_th\": %.6f, \"n\": %d, \"pos\": %d, \"rate\": %.6f, \"ci_lo\": %.6f, \"ci_hi\": %.6f, \"z_alpha\": %.6f, \"f_theory_lin\": %.6f, \"f_theory_renorm\": %.6f, \"nan_count\": %d}",
                    first ? "" : ",\n", alpha, tau_u, T_sim, 1.0 - 1.0/alpha, n_t, pos, rate, ci_lo, ci_hi, za, f_lin, f_ren, nans);
            first = 0;
            printf("[IV-B Tau a=%.2f tau=%.0f] %3d/%d (%.1f%%) z=%.3f F_lin=%.1f%%\n", alpha, tau_u, pos, n_t, 100.0*rate, za, 100.0*f_lin);
        }
    }
    fprintf(fp, "\n  ],\n");

    /* ---- Exp 3: Variance-Matched Compound-Poisson Jump-Diffusion ---- */
    double jd_etas[7] = {0.0, 0.50, 0.50, 0.50, 0.50, 0.50, 0.50};
    double jd_lams[7] = {0.0, 50.0, 10.0,  2.0,  0.5,  0.1, 0.02};
    int n_j = 250;
    double gauss_latch = 0.0, min_rare_latch = 1.0, min_ig_rate = 1.0;
    fprintf(fp, "  \"exp_jump_diffusion\": [\n");
    for (int idx = 0; idx < 7; idx++) {
        double eta = jd_etas[idx];
        double lam = jd_lams[idx];
        int ig_pos, end_ok, never_exit, nans;
        double mean_fet, mean_jumps;
        run_jump_diff_arm(seed_base, (uint64_t)(200 + idx), eta, lam, dt, n_j,
                          &ig_pos, &end_ok, &never_exit, &mean_fet, &mean_jumps, &nans);
        total_nans += nans;
        double ig_rate = (double)ig_pos / n_j;
        double ig_lo, ig_hi, lt_lo, lt_hi;
        wilson_ci95(ig_pos, n_j, &ig_lo, &ig_hi);
        double lt_rate = (double)never_exit / n_j;
        wilson_ci95(never_exit, n_j, &lt_lo, &lt_hi);
        double sigma_j = (eta > 0.0 && lam > 0.0) ? sqrt(2.0 * eta * QFE_D_DIFF / lam) : 0.0;
        if (idx == 0) gauss_latch = lt_rate;
        if (idx >= 5 && lt_rate < min_rare_latch) min_rare_latch = lt_rate;
        if (ig_rate < min_ig_rate) min_ig_rate = ig_rate;

        fprintf(fp, "    {\"label\": \"%s\", \"eta_j\": %.2f, \"lambda_j\": %.3f, \"sigma_j\": %.6f, \"n\": %d, "
                "\"ig_pos\": %d, \"ig_rate\": %.6f, \"ig_ci_lo\": %.6f, \"ig_ci_hi\": %.6f, "
                "\"latch_end_ok\": %d, \"latch_end_rate\": %.6f, \"latch_never_exit\": %d, \"latch_survival\": %.6f, "
                "\"latch_ci_lo\": %.6f, \"latch_ci_hi\": %.6f, \"mean_fet\": %.3f, \"mean_jumps_latch\": %.2f, \"nan_count\": %d}%s\n",
                (idx == 0 ? "Gaussian_ref" : "JumpDiff"), eta, lam, sigma_j, n_j,
                ig_pos, ig_rate, ig_lo, ig_hi,
                end_ok, (double)end_ok/n_j, never_exit, lt_rate, lt_lo, lt_hi, mean_fet, mean_jumps, nans,
                (idx < 6 ? "," : ""));
        printf("[IV-B JD eta=%.2f lam=%5.2f sigJ=%.3f] ig=%.1f%% latch_surv=%.1f%% end_ok=%.1f%% FET=%.1f\n",
               eta, lam, sigma_j, 100.0*ig_rate, 100.0*lt_rate, 100.0*end_ok/n_j, mean_fet);
    }
    fprintf(fp, "  ],\n");

    /* ---- Exp 4: Non-Gaussian (alpha=1.6) Orthogonal Fiber Audit ---- */
    double eps_list[6] = {0.000, 0.010, 0.015, 0.030, 0.060, 0.120};
    int n_f = 200;
    double fiber_ucl0 = 0.0, fiber_hmm12 = 1.0;
    const double alpha_f = 1.6;
    const double dt_inv_af = pow(dt, 1.0 / alpha_f);
    const double sigma_m = sqrt(2.0 * QFE_D_DIFF);
    const double sqrt_dt = sqrt(dt);
    const int steps_ig = (int)llround(5360.0 / dt);

    fprintf(fp, "  \"exp_levy_fiber\": [\n");
    for (int idx = 0; idx < 6; idx++) {
        double eps = eps_list[idx];
        double *omega = (double *)malloc((size_t)n_f * sizeof(double));
        int *q_bin = (int *)malloc((size_t)n_f * sizeof(int));
        int pos_m = 0, nans = 0;
        const double r_ig_g = r_ig - QFE_G;

        #pragma omp parallel for schedule(static) reduction(+:pos_m,nans)
        for (int i = 0; i < n_f; i++) {
            rng_t rng;
            rng_seed(&rng, seed_base, (uint64_t)(300 + idx), (uint64_t)i);
            double m = 0.0, u = 0.0, qp = 0.0;
            for (int s = 0; s < steps_ig; s++) {
                double m2 = m * m;
                double dm = (r_ig_g * m + QFE_A * m2 * m - QFE_B * m2 * m2 * m + QFE_H_TILDE + QFE_G * u) * dt
                            + sigma_m * sqrt_dt * rng_normal(&rng);
                double du = ((m - u) / QFE_TAU_U) * dt;
                double r_p = QFE_R_PERP0 + QFE_C_PERP * m2;
                double dqp = (r_p * qp - QFE_A_PERP * qp * qp * qp + eps * m) * dt
                             + gamma_p * dt_inv_af * rng_stable(&rng, alpha_f);
                m = qfe_clamp(m + dm, QFE_M_BOX);
                u = qfe_clamp(u + du, QFE_M_BOX);
                qp = qfe_clamp(qp + dqp, QFE_M_PERP);
            }
            if (!isfinite(m) || !isfinite(u) || !isfinite(qp)) nans++;
            omega[i] = m;
            q_bin[i] = (qp > 0.0) ? 1 : 0;
            if (m > 0.5) pos_m++;
        }
        total_nans += nans;
        int *bins = (int *)malloc((size_t)n_f * sizeof(int));
        compute_quantile_bins(omega, n_f, 4, bins);
        double h_plug, h_mm, lo5, ucl95;
        cond_entropy_binary_mm(q_bin, bins, n_f, 4, &h_plug, &h_mm);
        rng_t brng;
        rng_seed(&brng, seed_base, (uint64_t)(350 + idx), 0);
        cond_entropy_binary_boot_mm(q_bin, bins, n_f, 4, 2000, &brng, &lo5, &ucl95, NULL, NULL);
        double h_fp_gauss = fp_binary_entropy_1d(r_perp_ig, QFE_A_PERP, eps * m_ig_star, QFE_D_PERP, QFE_M_PERP);
        double l_qf12 = qfe_qf12_bound(eps, m_ig_star);
        if (idx == 0) fiber_ucl0 = ucl95;
        if (idx == 5) fiber_hmm12 = h_mm;

        fprintf(fp, "    {\"eps_leak\": %.3f, \"alpha_fiber\": %.2f, \"n\": %d, \"pos_m\": %d, \"h_plug\": %.6f, \"h_mm\": %.6f, \"mm_lo5\": %.6f, \"mm_ucl95\": %.6f, \"h_fp_gauss_ref\": %.6f, \"l_qf12_gauss_ref\": %.6f, \"nan_count\": %d}%s\n",
                eps, alpha_f, n_f, pos_m, h_plug, h_mm, lo5, ucl95, h_fp_gauss, l_qf12, nans, (idx < 5 ? "," : ""));
        printf("[IV-B LevyFiber eps=%.3f] H_plug=%.4f H_MM=%.4f UCL95=%.4f (Gauss H_FP=%.4f)\n",
               eps, h_plug, h_mm, ucl95, h_fp_gauss);
        free(omega); free(q_bin); free(bins);
    }
    fprintf(fp, "  ],\n");

    /* ---- Preregistered Gates IV-B.0 - IV-B.4 ---- */
    int g0 = (total_nans == 0);
    int g1 = null_ok;
    int g2 = ((p_emp_a[0] - p_emp_a[7]) >= 0.08) && (levy_rmse < 0.12);
    int g3 = ((gauss_latch - min_rare_latch) >= 0.15) && (min_ig_rate >= 0.85);
    int g4 = (fiber_ucl0 >= M_LN2) && (fiber_hmm12 < 0.35);
    int all_pass = g0 && g1 && g2 && g3 && g4;

    fprintf(fp, "  \"levy_rmse_vs_linear_theory\": %.6f,\n", levy_rmse);
    fprintf(fp, "  \"gates\": [\n");
    fprintf(fp, "    {\"id\": \"Gate_IVB.0\", \"name\": \"Zero NaN/Inf across all non-Gaussian runs\", \"passed\": %s, \"metric\": \"nans=%d\"},\n", g0?"true":"false", total_nans);
    fprintf(fp, "    {\"id\": \"Gate_IVB.1\", \"name\": \"Symmetric Levy nulls unbiased (p>0.01)\", \"passed\": %s, \"metric\": \"all_null_ok=%s\"},\n", g1?"true":"false", null_ok?"true":"false");
    fprintf(fp, "    {\"id\": \"Gate_IVB.2\", \"name\": \"Levy degradation >=8pp & RMSE vs F_Sa(z_a) < 0.12\", \"passed\": %s, \"metric\": \"P(2.0)-P(1.2)=%.1fpp, RMSE=%.4f\"},\n",
            g2?"true":"false", 100.0*(p_emp_a[0]-p_emp_a[7]), levy_rmse);
    fprintf(fp, "    {\"id\": \"Gate_IVB.3\", \"name\": \"Jump-diff latch fracture >=15pp & ignition >=85%%\", \"passed\": %s, \"metric\": \"Gauss=%.1f%% vs rare=%.1f%%, min_ig=%.1f%%\"},\n",
            g3?"true":"false", 100.0*gauss_latch, 100.0*min_rare_latch, 100.0*min_ig_rate);
    fprintf(fp, "    {\"id\": \"Gate_IVB.4\", \"name\": \"Levy fiber depth (UCL0>=ln2) & leak collapse (<0.35)\", \"passed\": %s, \"metric\": \"UCL0=%.4f, HMM(0.12)=%.4f\"}\n",
            g4?"true":"false", fiber_ucl0, fiber_hmm12);
    fprintf(fp, "  ],\n");
    fprintf(fp, "  \"all_gates_pass\": %s\n", all_pass ? "true" : "false");
    fprintf(fp, "}\n");
    fclose(fp);

    printf("[Stage IV-B] Done. levy_rmse=%.4f nans=%d all_pass=%s\n", levy_rmse, total_nans, all_pass ? "TRUE" : "FALSE");
    return 0;
}
