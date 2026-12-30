#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <omp.h>
#include "qfe_core.h"

/* Stage 0 Baseline Regression Check:
 * Verifies exact parity with Stage II (4-arm Snowball battery) and Stage III (2-DOF orthogonal fiber)
 * plus numerical checks on Gil-Pelaez CDF (alpha=2.0 vs norm_cdf) and FP 1D equilibrium entropy. */

typedef struct {
    const char *name;
    double h_sys;
    double g;
    double theta_u;
    double T_sim;
    int pos;
    int neg;
    int mid;
    int n;
    double rate;
    double ci_lo;
    double ci_hi;
    double h_sign;
    double p_binom;
    int nan_count;
} arm_result_t;

typedef struct {
    double eps_leak;
    double beta_perp;
    int pos_m;
    int latch_ok;
    int n;
    double h_plug;
    double h_mm;
    double mm_lo5;
    double mm_ucl95;
    double h_fp;
    double l_qf12;
    double h_sign;
    double mi_plug;
    int nan_count;
} s3_result_t;

int main(void) {
    const uint64_t seed_base = 2026123000ULL;
    const double dt = 0.01;
    const double sqrt_dt = sqrt(dt);
    const double r_ig = qfe_r_eff(2.0);
    const double m_ig_star = qfe_solve_m_star(r_ig);
    const double m_sv_star = qfe_solve_m_star(QFE_R0);
    const double sigma_m = sqrt(2.0 * QFE_D_DIFF);
    const double sigma_p = sqrt(2.0 * QFE_D_PERP);
    const double lambda_cool = (QFE_G - r_ig) * (QFE_G - r_ig) * QFE_TAU_U / QFE_G;
    const double z0 = QFE_H_TILDE * sqrt((QFE_G - r_ig) * QFE_TAU_U / (QFE_D_DIFF * r_ig));

    /* Numerical verification: Gil-Pelaez alpha=2.0 vs norm_cdf */
    double max_cdf_err = 0.0;
    double test_z[7] = {-3.0, -2.0, -0.5, 0.0, 0.5, 2.0, 3.0};
    for (int i = 0; i < 7; i++) {
        double z = test_z[i];
        double f_gp = stable_cdf(z * M_SQRT2, 2.0);
        double f_nm = norm_cdf(z);
        double err = fabs(f_gp - f_nm);
        if (err > max_cdf_err) max_cdf_err = err;
    }
    /* Also verify general Simpson path directly at alpha=1.999999999 vs norm_cdf */
    double max_simpson_err = 0.0;
    for (int i = 0; i < 7; i++) {
        double z = test_z[i];
        double f_gp = stable_cdf(z * M_SQRT2, 1.999999);
        double f_nm = norm_cdf(z);
        double err = fabs(f_gp - f_nm);
        if (err > max_simpson_err) max_simpson_err = err;
    }
    double h_fp_zero = fp_binary_entropy_1d(QFE_R_PERP0 + QFE_C_PERP * m_ig_star * m_ig_star, QFE_A_PERP, 0.0, QFE_D_PERP, QFE_M_PERP);
    double fp_zero_err = fabs(h_fp_zero - M_LN2);

    /* Stage II 4-arm Snowball battery */
    arm_result_t arms[4] = {
        {"SNOWBALL_GRAIN",    QFE_H_SYS, QFE_G, 0.0, 5360.0, 0,0,0,200, 0,0,0,0,0,0},
        {"SNOWBALL_NULL",     0.0,       QFE_G, 0.0, 5360.0, 0,0,0,200, 0,0,0,0,0,0},
        {"NO_LOOP_PLAN_B",    QFE_H_SYS, 0.0,   0.0, 120.0,  0,0,0,200, 0,0,0,0,0,0},
        {"EQUILIBRIUM_NOISE", QFE_H_SYS, QFE_G, 1.0, 5360.0, 0,0,0,200, 0,0,0,0,0,0},
    };

    for (int a = 0; a < 4; a++) {
        int n = arms[a].n;
        int steps = (int)llround(arms[a].T_sim / dt);
        double h_tilde = arms[a].h_sys / sqrt((double)QFE_N_NODE_REF);
        double g = arms[a].g;
        double theta_u = arms[a].theta_u;
        double sigma_u = (g > 0.0 && theta_u > 0.0) ? sqrt(2.0 * theta_u * QFE_D_DIFF / (g * QFE_TAU_U)) : 0.0;
        int pos = 0, neg = 0, mid = 0, nans = 0;
        int *signs = (int *)malloc((size_t)n * sizeof(int));

        #pragma omp parallel for schedule(static) reduction(+:pos,neg,mid,nans)
        for (int i = 0; i < n; i++) {
            rng_t rng;
            rng_seed(&rng, seed_base, (uint64_t)(10 + a), (uint64_t)i);
            double m = 0.0, u = 0.0;
            double r_minus_g = r_ig - g;
            for (int s = 0; s < steps; s++) {
                double m2 = m * m;
                double dm = (r_minus_g * m + QFE_A * m2 * m - QFE_B * m2 * m2 * m + h_tilde + g * u) * dt
                            + sigma_m * sqrt_dt * rng_normal(&rng);
                if (g > 0.0) {
                    double du = ((m - u) / QFE_TAU_U) * dt;
                    if (sigma_u > 0.0) du += sigma_u * sqrt_dt * rng_normal(&rng);
                    u = qfe_clamp(u + du, QFE_M_BOX);
                }
                m = qfe_clamp(m + dm, QFE_M_BOX);
            }
            if (!isfinite(m) || !isfinite(u)) nans++;
            if (m > 0.5) { pos++; signs[i] = 1; }
            else if (m < -0.5) { neg++; signs[i] = 0; }
            else { mid++; signs[i] = (m >= 0.0) ? 1 : 0; }
        }
        arms[a].pos = pos;
        arms[a].neg = neg;
        arms[a].mid = mid;
        arms[a].rate = (double)pos / (double)n;
        arms[a].nan_count = nans;
        wilson_ci95(pos, n, &arms[a].ci_lo, &arms[a].ci_hi);
        arms[a].p_binom = binom_pvalue_two_sided(pos, n);
        arms[a].h_sign = marginal_entropy_binary(signs, n);
        free(signs);
    }

    /* Stage III 2-DOF Orthogonal Fiber check */
    double eps_list[3] = {0.000, 0.015, 0.120};
    s3_result_t s3[3];
    for (int e = 0; e < 3; e++) {
        double eps = eps_list[e];
        int n = 200;
        int steps_ig = (int)llround(5360.0 / dt);
        int steps_lt = (int)llround(1000.0 / dt);
        double *omega = (double *)malloc((size_t)n * sizeof(double));
        int *q_bin = (int *)malloc((size_t)n * sizeof(int));
        int *m_sign = (int *)malloc((size_t)n * sizeof(int));
        int pos_m = 0, latch_ok = 0, nans = 0;

        #pragma omp parallel for schedule(static) reduction(+:pos_m,latch_ok,nans)
        for (int i = 0; i < n; i++) {
            rng_t rng;
            rng_seed(&rng, seed_base, (uint64_t)(100 + e), (uint64_t)i);
            double m = 0.0, u = 0.0, qp = 0.0;
            double r_minus_g = r_ig - QFE_G;
            for (int s = 0; s < steps_ig; s++) {
                double m2 = m * m;
                double dm = (r_minus_g * m + QFE_A * m2 * m - QFE_B * m2 * m2 * m + QFE_H_TILDE + QFE_G * u) * dt
                            + sigma_m * sqrt_dt * rng_normal(&rng);
                double du = ((m - u) / QFE_TAU_U) * dt;
                double r_p = QFE_R_PERP0 + QFE_C_PERP * m2;
                double dqp = (r_p * qp - QFE_A_PERP * qp * qp * qp + eps * m) * dt
                             + sigma_p * sqrt_dt * rng_normal(&rng);
                m = qfe_clamp(m + dm, QFE_M_BOX);
                u = qfe_clamp(u + du, QFE_M_BOX);
                qp = qfe_clamp(qp + dqp, QFE_M_PERP);
            }
            if (!isfinite(m) || !isfinite(u) || !isfinite(qp)) nans++;
            omega[i] = m;
            q_bin[i] = (qp > 0.0) ? 1 : 0;
            m_sign[i] = (m > 0.0) ? 1 : 0;
            if (m > 0.5) pos_m++;

            /* Post-sever latch test (Gamma -> 0) */
            double r_sv_minus_g = QFE_R0 - QFE_G;
            for (int s = 0; s < steps_lt; s++) {
                double m2 = m * m;
                double dm = (r_sv_minus_g * m + QFE_A * m2 * m - QFE_B * m2 * m2 * m + QFE_H_TILDE + QFE_G * u) * dt
                            + sigma_m * sqrt_dt * rng_normal(&rng);
                double du = ((m - u) / QFE_TAU_U) * dt;
                double r_p = QFE_R_PERP0 + QFE_C_PERP * m2;
                double dqp = (r_p * qp - QFE_A_PERP * qp * qp * qp + eps * m) * dt
                             + sigma_p * sqrt_dt * rng_normal(&rng);
                m = qfe_clamp(m + dm, QFE_M_BOX);
                u = qfe_clamp(u + du, QFE_M_BOX);
                qp = qfe_clamp(qp + dqp, QFE_M_PERP);
            }
            if (m > 0.5) latch_ok++;
        }

        int *bins = (int *)malloc((size_t)n * sizeof(int));
        compute_quantile_bins(omega, n, 4, bins);
        double h_plug, h_mm, lo5, ucl95, mi_plug, mi_mm;
        cond_entropy_binary_mm(q_bin, bins, n, 4, &h_plug, &h_mm);
        rng_t brng;
        rng_seed(&brng, seed_base, (uint64_t)(200 + e), 0);
        cond_entropy_binary_boot_mm(q_bin, bins, n, 4, 2000, &brng, &lo5, &ucl95, NULL, NULL);
        pairwise_mi_binary(q_bin, m_sign, n, &mi_plug, &mi_mm);

        s3[e].eps_leak = eps;
        s3[e].beta_perp = eps * m_ig_star / QFE_D_PERP;
        s3[e].pos_m = pos_m;
        s3[e].latch_ok = latch_ok;
        s3[e].n = n;
        s3[e].h_plug = h_plug;
        s3[e].h_mm = h_mm;
        s3[e].mm_lo5 = lo5;
        s3[e].mm_ucl95 = ucl95;
        s3[e].h_fp = fp_binary_entropy_1d(QFE_R_PERP0 + QFE_C_PERP * m_ig_star * m_ig_star, QFE_A_PERP, eps * m_ig_star, QFE_D_PERP, QFE_M_PERP);
        s3[e].l_qf12 = qfe_qf12_bound(eps, m_ig_star);
        s3[e].h_sign = marginal_entropy_binary(m_sign, n);
        s3[e].mi_plug = mi_plug;
        s3[e].nan_count = nans;

        free(omega); free(q_bin); free(m_sign); free(bins);
    }

    int total_nans = 0;
    for (int a = 0; a < 4; a++) total_nans += arms[a].nan_count;
    for (int e = 0; e < 3; e++) total_nans += s3[e].nan_count;

    int gate0_pass = (total_nans == 0 && max_cdf_err < 1e-12 && max_simpson_err < 1e-5 && fp_zero_err < 1e-12);
    int gate1_pass = (arms[0].ci_lo >= 0.95);
    int gate2_pass = (arms[1].p_binom > 0.05 && arms[2].rate < 0.70 && arms[3].rate < 0.70);
    int gate3_pass = (s3[0].mm_ucl95 >= M_LN2 && s3[2].h_mm < 0.12 && s3[0].latch_ok >= 190);
    int all_pass = gate0_pass && gate1_pass && gate2_pass && gate3_pass;

    FILE *fp = fopen("../results/stage0_baseline.json", "w");
    if (!fp) { perror("fopen results/stage0_baseline.json"); return 1; }
    fprintf(fp, "{\n");
    fprintf(fp, "  \"stage\": \"Stage 0 (Baseline Regression: Stage II & III Parity)\",\n");
    fprintf(fp, "  \"epistemic_scope\": \"L0-L3\",\n");
    fprintf(fp, "  \"two_ledger_tag\": \"EXISTING_THEORY_SUFFICIENT\",\n");
    fprintf(fp, "  \"seed_base\": %llu,\n", (unsigned long long)seed_base);
    fprintf(fp, "  \"dt\": %.4f,\n", dt);
    fprintf(fp, "  \"params\": {\"r_ignite\": %.8f, \"m_ig_star\": %.8f, \"m_sv_star\": %.8f, \"lambda_cool\": %.6f, \"z0\": %.6f, \"phi_z0\": %.6f, \"eps_crit_qf12\": %.6f},\n",
            r_ig, m_ig_star, m_sv_star, lambda_cool, z0, norm_cdf(z0), QFE_EPS_CRIT);
    fprintf(fp, "  \"numerical_checks\": {\"max_cdf_alpha2_err\": %.3e, \"max_simpson_gil_pelaez_err\": %.3e, \"h_fp_zero\": %.12f, \"fp_zero_err\": %.3e, \"total_nans\": %d},\n",
            max_cdf_err, max_simpson_err, h_fp_zero, fp_zero_err, total_nans);
    fprintf(fp, "  \"stage2_arms\": [\n");
    for (int a = 0; a < 4; a++) {
        fprintf(fp, "    {\"name\": \"%s\", \"h_sys\": %.4f, \"g\": %.2f, \"theta_u\": %.2f, \"T_sim\": %.1f, \"pos\": %d, \"neg\": %d, \"mid\": %d, \"n\": %d, \"rate\": %.6f, \"ci_lo\": %.6f, \"ci_hi\": %.6f, \"h_sign\": %.6f, \"p_binom\": %.6f, \"nan_count\": %d}%s\n",
                arms[a].name, arms[a].h_sys, arms[a].g, arms[a].theta_u, arms[a].T_sim,
                arms[a].pos, arms[a].neg, arms[a].mid, arms[a].n, arms[a].rate,
                arms[a].ci_lo, arms[a].ci_hi, arms[a].h_sign, arms[a].p_binom, arms[a].nan_count,
                (a < 3 ? "," : ""));
    }
    fprintf(fp, "  ],\n");
    fprintf(fp, "  \"stage3_fiber_check\": [\n");
    for (int e = 0; e < 3; e++) {
        fprintf(fp, "    {\"eps_leak\": %.4f, \"beta_perp\": %.6f, \"pos_m\": %d, \"latch_ok\": %d, \"n\": %d, \"h_plug\": %.6f, \"h_mm\": %.6f, \"mm_lo5\": %.6f, \"mm_ucl95\": %.6f, \"h_fp\": %.6f, \"l_qf12\": %.6f, \"h_sign\": %.6f, \"mi_plug\": %.6f, \"nan_count\": %d}%s\n",
                s3[e].eps_leak, s3[e].beta_perp, s3[e].pos_m, s3[e].latch_ok, s3[e].n,
                s3[e].h_plug, s3[e].h_mm, s3[e].mm_lo5, s3[e].mm_ucl95, s3[e].h_fp,
                s3[e].l_qf12, s3[e].h_sign, s3[e].mi_plug, s3[e].nan_count,
                (e < 2 ? "," : ""));
    }
    fprintf(fp, "  ],\n");
    fprintf(fp, "  \"gates\": [\n");
    fprintf(fp, "    {\"id\": \"Gate_0.0\", \"name\": \"Numerical core & zero NaN\", \"passed\": %s, \"metric\": \"max_simpson_err=%.2e, fp_err=%.2e, nans=%d\"},\n",
            gate0_pass ? "true" : "false", max_simpson_err, fp_zero_err, total_nans);
    fprintf(fp, "    {\"id\": \"Gate_0.1\", \"name\": \"Stage II SNOWBALL_GRAIN LCB >= 95%%\", \"passed\": %s, \"metric\": \"%d/%d (%.1f%%, LCB %.1f%%)\"},\n",
            gate1_pass ? "true" : "false", arms[0].pos, arms[0].n, 100.0 * arms[0].rate, 100.0 * arms[0].ci_lo);
    fprintf(fp, "    {\"id\": \"Gate_0.2\", \"name\": \"Stage II controls (null p>0.05, no-loop/eq <70%%)\", \"passed\": %s, \"metric\": \"null=%.1f%%(p=%.3f), noloop=%.1f%%, eq=%.1f%%\"},\n",
            gate2_pass ? "true" : "false", 100.0 * arms[1].rate, arms[1].p_binom, 100.0 * arms[2].rate, 100.0 * arms[3].rate);
    fprintf(fp, "    {\"id\": \"Gate_0.3\", \"name\": \"Stage III depth (eps=0 UCL>=ln2) & collapse (eps=0.12 <0.12) & latch>=95%%\", \"passed\": %s, \"metric\": \"ucl0=%.4f, h12=%.4f, latch=%d/%d\"}\n",
            gate3_pass ? "true" : "false", s3[0].mm_ucl95, s3[2].h_mm, s3[0].latch_ok, s3[0].n);
    fprintf(fp, "  ],\n");
    fprintf(fp, "  \"all_gates_pass\": %s\n", all_pass ? "true" : "false");
    fprintf(fp, "}\n");
    fclose(fp);

    printf("[Stage 0] Done. max_simpson_err=%.3e fp_zero_err=%.3e nans=%d all_pass=%s\n",
           max_simpson_err, fp_zero_err, total_nans, all_pass ? "TRUE" : "FALSE");
    for (int a = 0; a < 4; a++) {
        printf("  %-18s: %3d/%d (%.1f%% [%.1f, %.1f]) H_sign=%.4f p=%.4f\n",
               arms[a].name, arms[a].pos, arms[a].n, 100.0*arms[a].rate, 100.0*arms[a].ci_lo, 100.0*arms[a].ci_hi, arms[a].h_sign, arms[a].p_binom);
    }
    for (int e = 0; e < 3; e++) {
        printf("  Stage3 eps=%.3f : H_plug=%.4f H_MM=%.4f UCL95=%.4f H_FP=%.4f L_QF12=%.4f latch=%d/%d\n",
               s3[e].eps_leak, s3[e].h_plug, s3[e].h_mm, s3[e].mm_ucl95, s3[e].h_fp, s3[e].l_qf12, s3[e].latch_ok, s3[e].n);
    }
    return all_pass ? 0 : 2;
}
