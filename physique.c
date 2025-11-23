#include "physique.h"
#include <math.h>

const Planete PLANETS[N_PLANETS] = {
    //       nom      g      e     mu    rho_air
    {"Lune",    1.62, 0.30, 0.90, 0.00},
    {"Terre",   9.81, 0.75, 0.85, 1.20},
    {"Mars",    3.71, 0.50, 0.90, 0.02},
    {"Jupiter", 24.79,0.80, 0.80, 5.00}
};

void update_particule(Particule* p, const Planete* pl, double dt, double sol_y) {
    if (!p->active) return;

    // --- Parametres physiques "particule" ---
    const double m  = 1.0;    // masse arbitraire
    const double Cd = 0.47;   // coef de trainee d'une sphere
    const double A  = 0.01;   // surface frontale (unites arbitraires)

    // --- Gravite + trainee ---
    double vx = p->vx;
    double vy = p->vy;
    double v  = sqrt(vx*vx + vy*vy);

    double ax = 0.0;
    double ay = pl->g;  // gravite vers le bas (axe y vers le bas comme ton rendu)

    if (v > 1e-6 && pl->rho_air > 0.0) {
        // force de trainee ~ rho * Cd * A * v^2
        double k = 0.5 * pl->rho_air * Cd * A / m;
        double Fdrag = k * v * v;

        // direction opposee a la vitesse
        double ax_drag = -Fdrag * (vx / v);
        double ay_drag = -Fdrag * (vy / v);

        ax += ax_drag;
        ay += ay_drag;
    }

    // integration vitesse + position
    p->vx += ax * dt;
    p->vy += ay * dt;

    p->x  += p->vx * dt;
    p->y  += p->vy * dt;

    // --- Collision avec le sol + rebond ---
    if (p->y >= sol_y) {
        p->y = sol_y;

        // composante normale (verticale) : rebond avec restitution
        p->vy = -p->vy * pl->e;

        // composante tangentielle (horizontale) : friction au sol
        p->vx *= pl->mu;

        // si le mouvement devient tres faible -> on arrete
        const double V_STOP = 0.2;
        if (fabs(p->vy) < V_STOP && fabs(p->vx) < V_STOP) {
            p->vy = 0.0;
            p->vx = 0.0;
            p->active = 0;
        }
    }
}