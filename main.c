#include "physique.h"
#include <stdio.h>
#include <math.h>
#include <SDL.h>
#include <SDL_ttf.h>

#define WINDOW_WIDTH 1400
#define WINDOW_HEIGHT 800

typedef struct {
    double x;
    double y;
} Point;

typedef struct 
{
    double x; 
    double y_top; 
    double y_bottom; 
} Wall;

#define MAX_WALLS 64

#define MAX_TRAJ_POINTS 3000

// texte
void draw_text(SDL_Renderer* renderer, TTF_Font* font,
               int x, int y, const char* text, SDL_Color color) {
    SDL_Surface* surface = TTF_RenderText_Blended(font, text, color);
    if (!surface) return; 

    SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer, surface);
    if (!texture) {
        SDL_FreeSurface(surface);
        return; 
    }

    SDL_Rect dstrect = { x, y, surface->w, surface->h };
    SDL_RenderCopy(renderer, texture, NULL, &dstrect);

    SDL_FreeSurface(surface);
    SDL_DestroyTexture(texture);
}

int point_in_rect(int x, int y, int rx, int ry, int rw, int rh) {
    return (x >= rx && x <= rx + rw &&
            y >= ry && y <= ry + rh);
}

void draw_checkbox(SDL_Renderer* renderer, TTF_Font* font,
                   int x, int y, int checked, const char* label, SDL_Color color) {
    SDL_Rect box = { x, y, 18, 18 };
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
    SDL_RenderDrawRect(renderer, &box);
    if (checked) {
        SDL_Rect fill = { x + 3, y + 3, 18-6, 18-6 };
        SDL_RenderFillRect(renderer, &fill);
    }
    draw_text(renderer, font, x + 25, y - 2, label, color);
}

int main(void) {
    // toggles
    int enable_drag = 1;  // trainée de l'air
    int enable_bounce = 1;  // rebonds
    int enable_friction = 1;  // friction sol
    int enable_gravity = 1;  // gravité
    int follow_particle = 1;

    int choice = 0; 

    double sim_time = 0.0;
    double vmax = 0.0;
    double mass = 1.0;

    double cam_x = 0.0;
    double cam_y = 0.0;

    int drag_start_x = 0;
    int drag_start_y = 0;
    int drag_current_x = 0;
    int drag_current_y = 0;

    int mode_edit_walls = 0; 
    int is_shot_drag = 0; 
    int is_wall_drag = 0;
    int is_cam_drag = 0;

    int cam_drag_start_x = 0; 
    int cam_drag_start_y = 0; 
    double cam_start_x = 0.0; 
    double cam_start_y = 0.0; 

    int wall_start_x = 0; 
    int wall_start_y = 0; 
    int wall_current_x = 0;
    int wall_current_y = 0;

    double scale = 30.0;

    const double MIN_SCALE = 5.0;    // > 0 sinon division par 0
    const double MAX_SCALE = 200.0;
    const double ZOOM_FACTOR = 1.1;


    printf("Choix de planetes :\n"); 
    for (int i = 0; i < N_PLANETS; i++){
        printf("%d) %s (g = %.2f)\n", i, PLANETS[i].nom, PLANETS[i].g);
    }
    printf("Votre choix (0-%d) : ", N_PLANETS - 1);
    if (scanf("%d", &choice) != 1 || choice < 0 || choice >= N_PLANETS) {
        printf("Choix invalide, on prend la Terre par defaut.\n");
        choice = 1; // Terre
    }

    Wall walls[MAX_WALLS];
    int wall_count = 0; 
    Planete planete = PLANETS[choice];
    printf("\n>> Simulation sur %s (g = %.2f)\n\n", planete.nom, planete.g);

    // --- SDL ---
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        SDL_Log("Erreur d'initialisation de SDL : %s\n", SDL_GetError());
        return 1;
    }
    if (TTF_Init() != 0) {
        SDL_Log("Erreur d'initialisation de TTF : %s\n", TTF_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_Window *window = SDL_CreateWindow(
        "Simulation Gravite",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        WINDOW_WIDTH, WINDOW_HEIGHT,
        0
    );
    if (!window){
        SDL_Log("SDL_CreateWindow Error: %s\n", SDL_GetError());
        TTF_Quit();
        SDL_Quit();
        return 1;
    }

    SDL_Renderer *render = SDL_CreateRenderer(
        window, -1, 
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC
    );
    if (!render){
        SDL_Log("SDL_CreateRenderer Error: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        TTF_Quit();
        SDL_Quit();
        return 1;
    }

    TTF_Font* font = TTF_OpenFont("/System/Library/Fonts/Supplemental/Arial.ttf", 18);
    if (!font) {
        SDL_Log("TTF_OpenFont Error: %s\n", TTF_GetError());
        SDL_DestroyRenderer(render);
        SDL_DestroyWindow(window);
        TTF_Quit();
        SDL_Quit();
        return 1;
    }

    // --- Physique ---
    double sol_y = 0.0;
    Particule p = { 0.0, -5.0, 10.0, -30.0, 1};
    double hmax = -p.y;
    Point trajectoires[MAX_TRAJ_POINTS];
    int traj_count = 0;

    trajectoires[traj_count].x = p.x;
    trajectoires[traj_count].y = p.y;
    traj_count++;

    int running = 1;
    Uint64 now = SDL_GetPerformanceCounter();
    Uint64 last = now;

    while (running){
        // --- Evenements ---
        SDL_Event e; 
        while (SDL_PollEvent(&e)){
            if (e.type == SDL_QUIT){
                running = 0;
            } else if (e.type == SDL_KEYDOWN){
                if (e.key.keysym.sym == SDLK_ESCAPE){
                    running = 0;
                }
            } else if (e.type == SDL_MOUSEBUTTONDOWN){
                if (e.button.button == SDL_BUTTON_LEFT){
                    int mx = e.button.x;
                    int my = e.button.y;

                    // zones des cases
                    int box_x = 20; 
                    int box_y0 = 270;
                    int box_w = 18;
                    int box_h = 18;
                    int box_step = 30;

                    if (point_in_rect(mx, my, box_x, box_y0 + 0 * box_step, box_w, box_h)){
                        enable_drag = !enable_drag;
                    } else if (point_in_rect(mx, my, box_x, box_y0 + 1 * box_step, box_w, box_h)){
                        enable_bounce = !enable_bounce;
                    } else if (point_in_rect(mx, my, box_x, box_y0 + 2 * box_step, box_w, box_h)){
                        enable_friction = !enable_friction;
                    } else if (point_in_rect(mx, my, box_x, box_y0 + 3 * box_step, box_w, box_h)){
                        enable_gravity = !enable_gravity;
                    } else if (point_in_rect(mx, my, box_x, box_y0 + 4 * box_step, box_w, box_h)){
                        mode_edit_walls = !mode_edit_walls;
                    } else if (point_in_rect(mx, my, box_x, box_y0 + 5 * box_step, box_w, box_h)){
                        follow_particle = !follow_particle;
                    } else {
                        if (mode_edit_walls){
                            is_wall_drag = 1; 
                            wall_start_x = mx;
                            wall_start_y = my;
                            wall_current_x = mx; 
                            wall_current_y = my; 
                        } else {
                            is_shot_drag = 1; 
                            drag_start_x = mx;
                            drag_start_y = my;
                            drag_current_x = mx;
                            drag_current_y = my;
                        }
                    }
                } else if (e.button.button == SDL_BUTTON_RIGHT){
                        is_cam_drag = 1; 
                        cam_drag_start_x = e.button.x; 
                        cam_drag_start_y = e.button.y; 
                        cam_start_x = cam_x;
                        cam_start_y = cam_y;
                }
            } else if (e.type == SDL_MOUSEBUTTONUP){
                if (e.button.button == SDL_BUTTON_LEFT){
                    int mx = e.button.x;
                    int my = e.button.y;
                    if (is_shot_drag && !mode_edit_walls){
                        is_shot_drag = 0;
                        double dx = (double)(mx - drag_start_x);
                        double dy = (double)(my - drag_start_y);
                        double power = 5.0; // conversion pixels -> vitesse

                        // impulsion (mode "slingshot")
                        p.vx += -dx * power / scale;
                        p.vy += -dy * power / scale;
                        p.active = 1;

                        sim_time = 0.0;
                        vmax = 0.0;
                        hmax = -p.y;
                        traj_count = 0;
                        trajectoires[traj_count].x = p.x;
                        trajectoires[traj_count].y = p.y;
                        traj_count++;
                    }else if (is_wall_drag && mode_edit_walls){
                        is_wall_drag = 0; 
                            if (wall_count < MAX_WALLS){
                                double x0_world = (wall_start_x   - WINDOW_WIDTH  / 2) / scale + cam_x;
                                double y0_world = (wall_start_y   - WINDOW_HEIGHT / 2) / scale + cam_y;
                                double x1_world = (wall_current_x - WINDOW_WIDTH  / 2) / scale + cam_x;
                                double y1_world = (wall_current_y - WINDOW_HEIGHT / 2) / scale + cam_y;


                                double wx = 0.5 * (x0_world + x1_world);
                                double y_top = fmin(y0_world, y1_world);
                                double y_bottom = fmax(y0_world, y1_world);
                                
                                if (fabs(y_bottom - y_top) > 0.1) {
                                    walls[wall_count].x       = wx;
                                    walls[wall_count].y_top   = y_top;
                                    walls[wall_count].y_bottom= y_bottom;
                                    wall_count++;
                                }
                            }
                        }
                    }else if (e.button.button == SDL_BUTTON_RIGHT){
                        is_cam_drag = 0; 
                    }
                }else if (e.type == SDL_MOUSEMOTION){
                    if (is_shot_drag){
                        drag_current_x = e.motion.x;
                        drag_current_y = e.motion.y;
                    }
                    if (is_wall_drag){
                        wall_current_x = e.motion.x; 
                        wall_current_y = e.motion.y; 
                    }
                    if (is_cam_drag){
                        int mx = e.motion.x;
                        int my = e.motion.y; 
                        int dx = mx - cam_drag_start_x; 
                        int dy = my - cam_drag_start_y; 
                        cam_x = cam_start_x - dx /scale; 
                        cam_y = cam_start_y - dy /scale; 
                    }

            } else if (e.type == SDL_MOUSEWHEEL){
                int mx, my;
                SDL_GetMouseState(&mx, &my);

                double world_x_before = (mx - WINDOW_WIDTH / 2) / scale + cam_x;
                double world_y_before = (my - WINDOW_HEIGHT / 2) / scale + cam_y;
                
                if (e.wheel.y > 0) scale *= ZOOM_FACTOR;
                else if (e.wheel.y < 0) scale /= ZOOM_FACTOR;

                if (scale < MIN_SCALE) scale = MIN_SCALE;
                if (scale > MAX_SCALE) scale = MAX_SCALE;

                double world_x_after = (mx - WINDOW_WIDTH / 2) / scale + cam_x;
                double world_y_after = (my - WINDOW_HEIGHT / 2) / scale + cam_y;
                cam_x += world_x_before - world_x_after;
                cam_y += world_y_before - world_y_after;
            }
        }

        // --- Temps ---
        last = now;
        now = SDL_GetPerformanceCounter();
        double dt = (double)(now - last) / (double)SDL_GetPerformanceFrequency();
        double old_x = p.x;
        double old_y = p.y;

        // --- Physique ---
        if (p.active){
            Planete eff = planete;
            if (!enable_gravity) eff.g      = 0.0;
            if (!enable_friction) eff.mu    = 1.0;
            if (!enable_bounce)   eff.e     = 0.0;
            if (!enable_drag)     eff.rho_air = 0.0;

            update_particule(&p, &eff, dt, sol_y);
            sim_time += dt;
        }

        if (p.active) {
            for (int i = 0; i < wall_count; i++){
                Wall* w = &walls[i];
                // Est-ce qu'on a traversé x = mur_x pendant ce dt ?
                int crossed_from_left  = (old_x < w->x && p.x >= w->x);
                int crossed_from_right = (old_x > w->x && p.x <= w->x);

                if ( (crossed_from_left || crossed_from_right) &&
                    p.y >= w ->y_top && p.y <= w->y_bottom ) {

                    // On plaque la particule sur le plan du mur
                    p.x = w->x;

                    // Rebond horizontal : inversion de vx + coefficient de restitution
                    double e_wall = 0.8;   // tu peux jouer avec cette valeur
                    double mu_wall = 0.9;

                    p.vx = -p.vx * e_wall;
                    p.vy *= mu_wall;  

                    // Si la vitesse globale est très faible, on arrête la particule
                    double V_STOP = 0.2;
                    if (fabs(p.vx) < V_STOP && fabs(p.vy) < V_STOP) {
                        p.vx = 0.0;
                        p.vy = 0.0;
                        p.active = 0;
                    }
                    break;
                }
            }
        }

        double speed = sqrt(p.vx * p.vx + p.vy * p.vy);
        if (speed > vmax) vmax = speed;

        // camera qui suit
        if (follow_particle && !is_cam_drag) {
            double follow = 0.15;
            cam_x += (p.x - cam_x) * follow;
            cam_y += (p.y - cam_y) * follow;
        }
        double height = -p.y;
        if (height > hmax) hmax = height;

        double g_effective = enable_gravity ? planete.g : 0.0;
        double Ec = 0.5 * mass * speed * speed;
        double Ep = mass * g_effective * height;
        double E_total = Ec + Ep;


        if (traj_count < MAX_TRAJ_POINTS) {
            if (traj_count == 0 ||
                p.x != trajectoires[traj_count - 1].x ||
                p.y != trajectoires[traj_count - 1].y) {
                trajectoires[traj_count].x = p.x;
                trajectoires[traj_count].y = p.y;
                traj_count++;
            }
        }

        // --- Rendu ---
        SDL_SetRenderDrawColor(render, 10, 10, 30, 255);
        SDL_RenderClear(render);

        // sol (y = 0 dans le monde)
        SDL_SetRenderDrawColor(render, 100, 255, 100, 255);
        double sx1 = (-10000 - cam_x) * scale + WINDOW_WIDTH/2;
        double sy1 = (sol_y - cam_y) * scale + WINDOW_HEIGHT/2;
        double sx2 = ( 10000 - cam_x) * scale + WINDOW_WIDTH/2;
        SDL_RenderDrawLine(render, sx1, sy1, sx2, sy1);

        //mur  
        SDL_SetRenderDrawColor(render, 150, 150, 255, 255);
        for (int i = 0; i < wall_count; i++) {
            double wx  = (walls[i].x      - cam_x) * scale + WINDOW_WIDTH  / 2;
            double wy1 = (walls[i].y_top  - cam_y) * scale + WINDOW_HEIGHT / 2;
            double wy2 = (walls[i].y_bottom - cam_y) * scale + WINDOW_HEIGHT / 2;
            SDL_RenderDrawLine(render, (int)wx, (int)wy1, (int)wx, (int)wy2);
        }

        // preview de mur si on est en drag d'édition
        if (is_wall_drag && mode_edit_walls) {
            SDL_SetRenderDrawColor(render, 150, 150, 255, 128);
            SDL_RenderDrawLine(render, wall_start_x, wall_start_y,
                                        wall_current_x, wall_current_y);
        }

        // trajectoire
        SDL_SetRenderDrawColor(render, 255, 255, 0, 255);
        for (int i = 1; i < traj_count; i++) {
            double x1 = (trajectoires[i - 1].x - cam_x) * scale + WINDOW_WIDTH  / 2;
            double y1 = (trajectoires[i - 1].y - cam_y) * scale + WINDOW_HEIGHT / 2;
            double x2 = (trajectoires[i].x - cam_x) * scale + WINDOW_WIDTH  / 2;
            double y2 = (trajectoires[i].y - cam_y) * scale + WINDOW_HEIGHT / 2;
            SDL_RenderDrawLine(render, (int)x1, (int)y1, (int)x2, (int)y2);
        }

        // flèche de tir
        if (is_shot_drag && !mode_edit_walls) {
            SDL_SetRenderDrawColor(render, 0, 255, 255, 255);
            SDL_RenderDrawLine(render, drag_start_x, drag_start_y, drag_current_x, drag_current_y);
        }

        // particule
        SDL_SetRenderDrawColor(render, 255, 255, 255, 255);
        int size = 10; 
        double screen_x = (p.x - cam_x) * scale + WINDOW_WIDTH  / 2;
        double screen_y = (p.y - cam_y) * scale + WINDOW_HEIGHT / 2;
        SDL_Rect rect = {
            (int)(screen_x - size / 2),
            (int)(screen_y - size / 2),
            size,
            size
        };
        SDL_RenderFillRect(render, &rect);

        // --- HUD ---
        char buffer[128];
        SDL_Color white = {255, 255, 255, 255};

        snprintf(buffer, sizeof(buffer), "Temps : %.2f s", sim_time);
        draw_text(render, font, 20, 20, buffer, white);

        snprintf(buffer, sizeof(buffer), "Vitesse : %.2f unites/s", speed);
        draw_text(render, font, 20, 50, buffer, white);

        snprintf(buffer, sizeof(buffer), "Gravite (%s) : %.2f", planete.nom, planete.g);
        draw_text(render, font, 20, 80, buffer, white);

        snprintf(buffer, sizeof(buffer), "Vmax : %.2f unites/s", vmax);
        draw_text(render, font, 20, 110, buffer, white);    

        snprintf(buffer, sizeof(buffer), "Hmax : %.2f unites", hmax);
        draw_text(render, font, 20, 140, buffer, white);

        snprintf(buffer, sizeof(buffer), "Ec : %.2f J", Ec);
        draw_text(render, font, 20, 170, buffer, white);

        snprintf(buffer, sizeof(buffer), "Ep : %.2f J", Ep);
        draw_text(render, font, 20, 200, buffer, white);

        snprintf(buffer, sizeof(buffer), "Energie totale : %.2f J", E_total);
        draw_text(render, font, 20, 230, buffer, white);

        snprintf(buffer, sizeof(buffer), "Mode : %s", mode_edit_walls ? "Edition murs" : "Tir");
        draw_text(render, font, 20, 260, buffer, white);       

        int box_x = 20;
        int box_y0 = 270;
        int box_step = 30;

        draw_checkbox(render, font, box_x, box_y0 + 0 * box_step,
                      enable_drag, "Trainee de l'air", white);
        draw_checkbox(render, font, box_x, box_y0 + 1 * box_step,
                      enable_bounce, "Rebonds", white);
        draw_checkbox(render, font, box_x, box_y0 + 2 * box_step,
                      enable_friction, "Friction sol", white);
        draw_checkbox(render, font, box_x, box_y0 + 3 * box_step,
                      enable_gravity, "Gravite", white);
        draw_checkbox(render, font, box_x, box_y0 + 4 * box_step, 
                      mode_edit_walls, "Edition murs", white);
        draw_checkbox(render, font, box_x, box_y0 + 5 * box_step, 
                      follow_particle, "Camera suit la particule", white); 
        SDL_RenderPresent(render);
    }

    TTF_CloseFont(font);
    SDL_DestroyRenderer(render);
    SDL_DestroyWindow(window);
    TTF_Quit();
    SDL_Quit();
    return 0; 
}