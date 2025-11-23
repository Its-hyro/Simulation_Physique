#ifndef PHYSIQUE_H
#define PHYSIQUE_H

typedef struct {
    const char* nom;
    double g;        // gravite (m/s^2)
    double e;        // coefficient de restitution (0..1)
    double mu;       // friction tangentielle au sol (0..1)
    double rho_air;  // densite de l'air (kg/m^3 approx, 0 = pas d'atmosphere)
} Planete;

typedef struct {
    double x;
    double y;
    double vx;
    double vy;
    int active;
} Particule;

#define N_PLANETS 4

extern const Planete PLANETS[N_PLANETS];

// Maintenant on passe la planete, pas juste g
void update_particule(Particule* p, const Planete* pl, double dt, double sol_y);

#endif