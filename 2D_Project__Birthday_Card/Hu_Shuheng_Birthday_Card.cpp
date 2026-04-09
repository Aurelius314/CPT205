// Author: Shuheng.Hu ID:2362132

#define FREEGLUT_STATIC
#include <GL/freeglut.h>
#include <cmath>
#include <functional>
#include <random>
#include <vector>
#include <algorithm>
#include <cstdlib>
#define PI 3.14159265358979323846
#pragma comment(linker, "/subsystem:\"windows\" /entry:\"mainCRTStartup\"")
const int GL_MULTISAMPLE = 0x809D;

const int windowWidth = 1000;
const int windowHeight = 600;
const int pixelSize = 3; // size of each "pixel" 
float birdX = 50.0f;      
float birdY = 60.0f;    

const float gravity = 2.0f;     
const float jumpSpeed = 25.0f; 
const float moveSpeed = 7.0f;  
float velocityY = 0.0f; // y-direction speed

bool isJumping = false;   
bool moveLeft = false;    
bool moveRight = false;   
bool isOnPlatform = false; 
float lastPlatformX = 0.0f; 

bool gotCardFlag = false;  
int enveTime = 0; // Envelope animation time          
float textY = 700.0f;      

// Restart prompt status
bool showRestartMsg = false;  
int restartMsgTimer = 0;      
const int restartMsgDuration = 180; // Prompt display duration (180 frames = 3 seconds)

// Screen vibration effect status
bool shakeScreen = false;
float shakeIntensity = 5.0f; 
int shakeDuration = 1000; 
int shakeStartTime = 0;
float cameraX = 0.0f;
float cameraY = 0.0f;

// Water flow animation status
float waterFlowOffset = 0.0f;      
const float waterFlowSpeed = 0.02f; 

// Cake related status
float cakeY = 150.0f;              
float cakeVelocity = 2.0f;         
bool cakeMovingUp = true;          

// Fireworks (balloons) related
struct Confetti {
    float x, y;
    float size;
    float fallSpeed;
    float color[3];
    int lifeTime;                  
};

struct Balloon {
    float x, y;
    bool exploded;
    std::vector<Confetti> confetti;
};

std::vector<Balloon> balloons;
int balloonTimer = 0;              
const float floatSpeed = 2.5f;     
const float swaySpeed = 0.8f;      
const float maxHeight = 550.0f;    
const int confettiLifeTime = 600;  

// Small fireworks related
struct Firework {
    float x, y;
    float vx, vy;                  
    float color[3];
    int lifeTime;                  
    float size;
};

struct FireworkBurst {
    float x, y;
    std::vector<Firework> particles;
    bool active;
};

std::vector<FireworkBurst> fireworkBursts;

// Big fireworks related
int bigFireworkTimer = 0;          
const int bigFireworkInterval = 180; 

// ========== Drawing auxiliary function ==========
void drawCircle(float cx, float cy, float r, int num_segments) {
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(cx, cy);
    for (int i = 0; i <= num_segments; i++) {
        float theta = 2.0f * PI * float(i) / float(num_segments);
        float x = r * cosf(theta);
        float y = r * sinf(theta);
        glVertex2f(cx + x, cy + y);
    }
    glEnd();
}

void drawEllipse(float cx, float cy, float rx, float ry, int num_segments) {
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(cx, cy);
    for (int i = 0; i <= num_segments; i++) {
        float theta = 2.0f * PI * float(i) / float(num_segments);
        float x = rx * cosf(theta);
        float y = ry * sinf(theta);
        glVertex2f(cx + x, cy + y);
    }
    glEnd();
}

// ========== Moving platform structure ==========
struct MovingPlatform {
    float x, y, width, height;
    float speed;
    float minX, maxX;
} movingPlatform = { 200.0f, 150.0f, 160.0f, 15.0f, 2.0f, 200.0f, 440.0f };

// Sky color interpolation (with intermediate buffer, using smoothstep)
float smoothstep(float edge0, float edge1, float x) {
    float t = (x - edge0) / (edge1 - edge0);
    t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
    return t * t * (3.0f - 2.0f * t);
}

// Gradient color scheme from fresh blue-green to romantic orange-pink
void interpolateColor(float x, int up, float* out_r, float* out_g, float* out_b) {
    float r0, g0, b0, r1, g1, b1;
    float t;

    if (up == 1) { 
        if (x < 350) { 
            r0 = 135; g0 = 206; b0 = 250;
            r1 = 160; g1 = 210; b1 = 255;
            t = smoothstep(0, 350, x);
        }
        else if (x < 700) { 
            r0 = 160; g0 = 210; b0 = 255;
            r1 = 120; g1 = 100; b1 = 180;
            t = smoothstep(350, 700, x);
        }
        else { 
            r0 = 120; g0 = 100; b0 = 180;
            r1 = 30; g1 = 30; b1 = 80;
            t = smoothstep(700, 1000, x);
        }
    }
    else { 
        if (x < 350) { 
            r0 = 230; g0 = 240; b0 = 250;
            r1 = 255; g1 = 230; b1 = 210;
            t = smoothstep(0, 350, x);
        }
        else if (x < 700) { 
            r0 = 255; g0 = 230; b0 = 210;
            r1 = 255; g1 = 200; b1 = 140;
            t = smoothstep(350, 700, x);
        }
        else { 
            r0 = 255; g0 = 200; b0 = 140;
            r1 = 50; g1 = 40; b1 = 100;
            t = smoothstep(700, 1000, x);
        }
    }
    *out_r = (r0 * (1.0f - t) + r1 * t) / 255.0f;
    *out_g = (g0 * (1.0f - t) + g1 * t) / 255.0f;
    *out_b = (b0 * (1.0f - t) + b1 * t) / 255.0f;
}


void drawSky() {
    glEnable(GL_SMOOTH);  // Enable smooth shading
    glBegin(GL_QUADS);

    float r, g, b;

    
    interpolateColor(birdX, 0, &r, &g, &b);
    glColor3f(r, g, b);
    glVertex2f(0, 0);                    
    glVertex2f(windowWidth, 0);          

    
    interpolateColor(birdX, 1, &r, &g, &b);
    glColor3f(r, g, b);
    glVertex2f(windowWidth, windowHeight); 
    glVertex2f(0, windowHeight);          

    glEnd();
    glDisable(GL_SMOOTH);  // Turn off smooth shading
}

double fractionalPart(int x, int y) {
    double result = (7.0 * x + 3.0 * y) / 93.0;
    return std::fmod(result, 1.0); 
}

float generatePseudoRandomNumber(int x, int y) {
    std::size_t seed = std::hash<int>()(x) ^ (std::hash<int>()(y) << 1);
    std::mt19937 rng(static_cast<unsigned int>(seed));
    std::uniform_int_distribution<int> dist(0, 100);
    float random = dist(rng) / 100.0f;
    return random;
}

struct Ground {
    int x, y, width, height;
};

Ground grounds[] = {
    {0, 0, 200, 50},       
    {600, 0, 400, 50}      
};

const int noiseResolution = pixelSize; // Noise resolution

void drawGround() {
    for (const auto& g : grounds) {
        // Ground layer (0-36)
        for (int x = g.x; x < g.x + g.width; x += noiseResolution) {
            for (int y = g.y; y < g.y + 36; y += noiseResolution) {
                float brownNoise = generatePseudoRandomNumber(x, y) * 0.2f;
                glColor3f(0.6f + brownNoise, 0.4f + brownNoise, 0.2f + brownNoise);
                glBegin(GL_QUADS);
                glVertex2f(x, y);
                glVertex2f(x + noiseResolution, y);
                glVertex2f(x + noiseResolution, y + noiseResolution);
                glVertex2f(x, y + noiseResolution);
                glEnd();
            }
        }

        // Mix layer (36-42)
        for (int x = g.x; x < g.x + g.width; x += noiseResolution) {
            for (int y = g.y + 36; y < g.y + 42; y += noiseResolution) {
                float randNoise = generatePseudoRandomNumber(x, y) * 0.2f;
                if (randNoise > 0.1f) {
                    float greenNoise = 0.5f + randNoise;
                    float redNoise = greenNoise - 0.2f;
                    glColor3f(redNoise, greenNoise, 0.2f);
                }
                else {
                    float brownNoise = randNoise;
                    glColor3f(0.6f + brownNoise, 0.4f + brownNoise, 0.2f + brownNoise);
                }
                glBegin(GL_QUADS);
                glVertex2f(x, y);
                glVertex2f(x + noiseResolution, y);
                glVertex2f(x + noiseResolution, y + noiseResolution);
                glVertex2f(x, y + noiseResolution);
                glEnd();
            }
        }

        // Grassland layer (42-50)
        for (int x = g.x; x < g.x + g.width; x += noiseResolution) {
            for (int y = g.y + 42; y < g.y + 50; y += noiseResolution) {
                float greenNoise = 0.5f + fractionalPart(x, y) * 0.2f;
                float redNoise = greenNoise - 0.2f;
                glColor3f(redNoise, greenNoise, 0.2f);
                glBegin(GL_QUADS);
                glVertex2f(x, y);
                glVertex2f(x + noiseResolution, y);
                glVertex2f(x + noiseResolution, y + noiseResolution);
                glVertex2f(x, y + noiseResolution);
                glEnd();
            }
        }

        // Draw scattered little flowers
        for (int x = g.x; x < g.x + g.width; x += 30) {
            float flowerSeed = generatePseudoRandomNumber(x, g.y);
            if (flowerSeed > 0.6f) { // About 40% of the positions have flowers
                float flowerX = x + (generatePseudoRandomNumber(x + 1, g.y + 1) * 20);
                float flowerY = g.y + 50 + (generatePseudoRandomNumber(x + 2, g.y + 2) * 3);

                // Flower stem
                glLineWidth(1.5f);
                glColor3f(0.2f, 0.6f, 0.2f);
                glBegin(GL_LINES);
                glVertex2f(flowerX, g.y + 50);
                glVertex2f(flowerX, flowerY + 3);
                glEnd();

                // Petals (5 pieces) - use pseudo-random color selection
                float colorChoice = generatePseudoRandomNumber(x + 3, g.y + 3);
                if (colorChoice < 0.33f) {
                    glColor3f(1.0f, 0.2f, 0.4f); 
                }
                else if (colorChoice < 0.66f) {
                    glColor3f(1.0f, 0.8f, 0.2f); 
                }
                else {
                    glColor3f(0.8f, 0.4f, 1.0f); 
                }

                for (int petal = 0; petal < 5; petal++) {
                    float angle = petal * 72.0f * PI / 180.0f;
                    float petalX = flowerX + 2.5f * cos(angle);
                    float petalY = flowerY + 2.5f * sin(angle);
                    drawCircle(petalX, petalY, 1.8f, 20);
                }

                // Flower center (orange-yellow)
                glColor3f(1.0f, 0.7f, 0.0f);
                drawCircle(flowerX, flowerY, 1.2f, 20);
            }
        }
    }
}

// ========== Draw lake water function ==========
void drawWater() {
    // Draw the blue lake background
    glColor3f(0.2f, 0.5f, 0.8f);
    glBegin(GL_QUADS);
    glVertex2f(200, 0);
    glVertex2f(600, 0);
    glVertex2f(600, 50);
    glVertex2f(200, 50);
    glEnd();

    // Draw dynamic flowing water ripples (using sine waves)
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // The first layer of ripples (light blue and translucent)
    glBegin(GL_QUAD_STRIP);
    glColor4f(0.4f, 0.7f, 0.95f, 0.4f);
    for (float x = 200; x <= 600; x += 5) {
        float wave1 = 3.0f * sin((x + waterFlowOffset * 50) * 0.05f);
        float wave2 = 2.0f * sin((x + waterFlowOffset * 50) * 0.08f + 1.5f);
        float y1 = 45 + wave1 + wave2;
        float y2 = 42 + wave1 + wave2;
        glVertex2f(x, y1);
        glVertex2f(x, y2);
    }
    glEnd();

    // Second layer of ripples (lighter blue)
    glBegin(GL_QUAD_STRIP);
    glColor4f(0.5f, 0.8f, 1.0f, 0.3f);
    for (float x = 200; x <= 600; x += 5) {
        float wave = 2.5f * sin((x + waterFlowOffset * 70) * 0.06f + 2.0f);
        float y1 = 35 + wave;
        float y2 = 32 + wave;
        glVertex2f(x, y1);
        glVertex2f(x, y2);
    }
    glEnd();

    // Third layer of ripples (white highlights)
    glBegin(GL_QUAD_STRIP);
    glColor4f(0.8f, 0.95f, 1.0f, 0.25f);
    for (float x = 200; x <= 600; x += 5) {
        float wave = 2.0f * sin((x + waterFlowOffset * 100) * 0.07f + 3.0f);
        float y1 = 25 + wave;
        float y2 = 23 + wave;
        glVertex2f(x, y1);
        glVertex2f(x, y2);
    }
    glEnd();

    // Draw the sparkles on the water surface (covering the entire water area)
    glPointSize(2.5f);
    glBegin(GL_POINTS);
    for (int i = 0; i < 80; i++) {
        // X coordinates are evenly distributed across the entire water area
        float baseX = 200 + (i * 5.0f);
        float flowX = baseX + sin((i * 0.5f + waterFlowOffset * 50) * 0.1f) * 10;

        // Y coordinates are randomly distributed in the water area
        float baseY = 10 + (i % 5) * 8.0f;
        float flowY = baseY + sin((i * 0.3f + waterFlowOffset * 30) * 0.15f) * 5;

        // Dynamic transparency (sparkling effect)
        float sparkle = sin((i * 0.8f + waterFlowOffset * 80) * 0.1f) * 0.3f + 0.4f;
        glColor4f(1.0f, 1.0f, 1.0f, sparkle);

        glVertex2f(flowX, flowY);
    }
    glEnd();

    glDisable(GL_BLEND);
}

void updateWaterFlow() {
    waterFlowOffset += waterFlowSpeed;
    if (waterFlowOffset > 1000.0f) {
        waterFlowOffset = 0.0f; 
    }
}


// ========== Draw mobile springboard function ==========
void drawMovingPlatform() {
    float x = movingPlatform.x;
    float y = movingPlatform.y;
    float w = movingPlatform.width;
    float h = movingPlatform.height;

    // === Shadow Effect ===
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.0f, 0.0f, 0.0f, 0.3f);
    glBegin(GL_QUADS);
    glVertex2f(x + 3, y - 3);
    glVertex2f(x + w + 3, y - 3);
    glVertex2f(x + w + 3, y + h - 3);
    glVertex2f(x + 3, y + h - 3);
    glEnd();
    glDisable(GL_BLEND);

    // === body (wood texture with gradient) ===
    glBegin(GL_QUADS);
    glColor3ub(210, 150, 60); 
    glVertex2f(x, y + h);
    glVertex2f(x + w, y + h);
    glColor3ub(160, 110, 40); 
    glVertex2f(x + w, y);
    glVertex2f(x, y);
    glEnd();

    glColor3ub(140, 95, 35);
    glLineWidth(1.5f);
    for (int i = 0; i < 5; i++) {
        float lineY = y + (h * i / 4.0f);
        glBegin(GL_LINES);
        glVertex2f(x + 5, lineY);
        glVertex2f(x + w - 5, lineY);
        glEnd();
    }
    
    glLineWidth(1.0f);
    glColor3ub(120, 80, 30);
    glBegin(GL_LINE_STRIP);
    for (float i = 0; i <= w; i += 5) {
        float waveY = y + h * 0.5f + 2.0f * sin(i * 0.3f);
        glVertex2f(x + i, waveY);
    }
    glEnd();

    // === Metal border (top and bottom) ===
    glColor3ub(192, 192, 192); 
    glLineWidth(3.0f);
    glBegin(GL_LINES);
    glVertex2f(x, y + h);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y);
    glVertex2f(x + w, y);
    glEnd();

    // === Rivet decoration (6 metal rivets) ===
    glColor3ub(255, 255, 255); 
    glLineWidth(1.5f);
    glBegin(GL_LINES);
    glVertex2f(x + 2, y + h - 1);
    glVertex2f(x + w - 2, y + h - 1);
    glEnd();

    // === Side decorative stripes ===
    glColor3ub(105, 105, 105); 
    float rivetPositions[6] = { 15.0f, 45.0f, 75.0f, 105.0f, 135.0f, 155.0f };
    for (int i = 0; i < 6; i++) {
        if (rivetPositions[i] < w - 5) {
            float rivetX = x + rivetPositions[i];
            float rivetY = y + h * 0.5f;

            
            drawCircle(rivetX, rivetY, 2.5f, 12);

            
            glColor3ub(192, 192, 192);
            drawCircle(rivetX - 0.5f, rivetY + 0.5f, 1.0f, 8);
            glColor3ub(105, 105, 105);
        }
    }

    glColor3ub(139, 90, 43);
    glLineWidth(2.5f);
    glBegin(GL_LINES);
    
    glVertex2f(x + 3, y + 2);
    glVertex2f(x + 3, y + h - 2);
    
    glVertex2f(x + w - 3, y + 2);
    glVertex2f(x + w - 3, y + h - 2);
    glEnd();

    // === Decorative pattern (diamond pattern in the middle) ===
    float centerX = x + w * 0.5f;
    float centerY = y + h * 0.5f;

    glColor3ub(255, 215, 0); 
    glLineWidth(2.0f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(centerX, centerY + 4);
    glVertex2f(centerX + 6, centerY);
    glVertex2f(centerX, centerY - 4);
    glVertex2f(centerX - 6, centerY);
    glEnd();

    // === Outer stroke (dark color, enhanced three-dimensional effect) ===
    glColor3ub(80, 50, 20);
    glLineWidth(2.5f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(x, y);
    glVertex2f(x + w, y);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y + h);
    glEnd();

    // === Top edge highlight (enhanced 3D effect) ===
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(1.0f, 1.0f, 0.8f, 0.5f);
    glLineWidth(1.5f);
    glBegin(GL_LINES);
    glVertex2f(x + 5, y + h - 2);
    glVertex2f(x + w - 5, y + h - 2);
    glEnd();
    glDisable(GL_BLEND);
}

// ========== Update moving platform position ==========

void updateMovingPlatform() {
    movingPlatform.x += movingPlatform.speed;

    // Move in the opposite direction when reaching the boundary
    if (movingPlatform.x <= movingPlatform.minX ||
        movingPlatform.x + movingPlatform.width >= movingPlatform.maxX + movingPlatform.width) {
        movingPlatform.speed = -movingPlatform.speed;
    }
}

// ========== Draw background building function ==========
void drawCB(float translationX, float translationY, float w) {
    glPushMatrix();
    glTranslatef(translationX, translationY, 0.0f);
    glScalef(1.2f, 1.2f, 1.0f); 

    glLineWidth(w); 
    glColor3f(0.6f, 0.5f, 0.5f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(300, 350);
    glVertex2f(330, 350);
    glVertex2f(340, 330);
    glVertex2f(360, 330);
    glVertex2f(360, 350);
    glVertex2f(500, 350);
    glVertex2f(500, 240);
    glVertex2f(460, 240);
    glVertex2f(460, 300);
    glVertex2f(420, 300);
    glVertex2f(380, 240);
    glVertex2f(300, 240);
    glEnd();

    // Dynamic lighting effects - top window
    if (birdX > 650) { glColor3f(.9f, .9f, 0.2f); }
    else glColor3f(0.5f, 0.5f, 0.8f);
    glBegin(GL_LINE_STRIP);
    glVertex2f(324, 350);
    glVertex2f(336, 325);
    glVertex2f(365, 325);
    glVertex2f(365, 350);
    glEnd();

    // Dynamic lighting effects - middle window
    if (birdX > 600) { glColor3f(.9f, .9f, 0.2f); }
    else glColor3f(0.5f, 0.5f, 0.8f);
    glBegin(GL_LINE_STRIP);
    glVertex2f(300, 240);
    glVertex2f(300, 235);
    glVertex2f(383, 235);
    glVertex2f(423, 295);
    glVertex2f(455, 295);
    glVertex2f(455, 235);
    glVertex2f(500, 235);
    glVertex2f(500, 240);
    glEnd();

    glColor3f(0.6f, 0.5f, 0.5f);
    glBegin(GL_LINE_STRIP);
    glVertex2f(310, 235);
    glVertex2f(310, 190);
    glEnd();
    glBegin(GL_LINE_STRIP);
    glVertex2f(490, 235);
    glVertex2f(490, 215);
    glEnd();

    // Trapezoid combination below
    glColor3f(0.6f, 0.5f, 0.5f);
    glBegin(GL_POLYGON);
    glVertex2f(300, 188);
    glVertex2f(300, 165);
    glVertex2f(500, 165);
    glVertex2f(500, 215);
    glVertex2f(435, 215);
    glEnd();

    
    if (birdX > 550) { glColor3f(.9f, .9f, 0.2f); }
    else glColor3f(0.5f, 0.6f, 1.0f);
    glBegin(GL_LINE_STRIP);
    glVertex2f(500, 210);
    glVertex2f(438, 210);
    glVertex2f(300, 183);
    glEnd();
    glBegin(GL_LINE_STRIP);
    glVertex2f(300, 170);
    glVertex2f(500, 170);
    glEnd();

    glColor3f(0.45f, 0.4f, 0.4f);
    glBegin(GL_POLYGON);
    glVertex2f(310, 165);
    glVertex2f(310, 145);
    glVertex2f(490, 145);
    glVertex2f(490, 165);
    glEnd();

    glPopMatrix();
}

void drawBuildings(float translationX, float translationY) {
    glPushMatrix();
    glTranslatef(translationX, translationY, 0.0f);

    glColor3ub(84, 140, 186); // Blue-gray skyline
    glLineWidth(3);
    glBegin(GL_LINE_STRIP);
    glVertex2f(-50, 0);
    glVertex2f(0, 0);

    
    for (int i = 300; i < 330; i++) {
        double angle = i * PI / 180.0;
        double x = 10 * cos(angle);
        double y = 10 * sin(angle) + 10;
        glVertex2f(x, y);
    }
    glVertex2f(8.5, 20);

    for (int i = 150; i > 100; i--) {
        double angle = i * PI / 180.0;
        double x = 10 * cos(angle) + 20;
        double y = 10 * sin(angle) + 20;
        glVertex2f(x, y);
    }

    glVertex2f(35, 30);
    glVertex2f(35, 5);

    
    for (int i = 210; i < 240; i++) {
        double angle = i * PI / 180.0;
        double x = 10 * cos(angle) + 44;
        double y = 10 * sin(angle) + 10;
        glVertex2f(x, y);
    }

    glVertex2f(55, 0);
    glVertex2f(57, 70);
    glVertex2f(62, 60);
    glVertex2f(64, 78);
    glVertex2f(67, 60);
    glVertex2f(70, 70);
    glVertex2f(73, 20);
    glVertex2f(100, 20);

    
    for (int i = 300; i < 380; i++) {
        double angle = i * PI / 180.0;
        double x = 10 * cos(angle) + 110;
        double y = 10 * sin(angle) + 30;
        glVertex2f(x, y);
    }
    for (int i = 90; i > 0; i--) {
        double angle = i * PI / 180.0;
        double x = 10 * cos(angle) + 120;
        double y = 10 * sin(angle) + 25;
        glVertex2f(x, y);
    }

    glVertex2f(135, 0);
    glVertex2f(170, 0);
    glVertex2f(165, 20);
    glVertex2f(175, 18);
    glVertex2f(185, 19);
    glVertex2f(193, 17);
    glVertex2f(205, 15);
    glVertex2f(204, 0);
    glVertex2f(235, 0);
    glVertex2f(237, 68);
    glVertex2f(245, 0);
    glVertex2f(246, 1);
    glVertex2f(247, 1);
    glVertex2f(248, 2);
    glVertex2f(249, 3);
    glVertex2f(250, 3);
    glVertex2f(251, 20);
    glVertex2f(261, 19);
    glVertex2f(264, 0);
    glVertex2f(290, 0);
    glVertex2f(291, 10);
    glVertex2f(301, 11);
    glVertex2f(303, 70);
    glVertex2f(340, 68);
    glVertex2f(342, 4);

    
    for (int i = 210; i < 270; i++) {
        double angle = i * PI / 180.0;
        double x = 10 * cos(angle) + 350;
        double y = 10 * sin(angle) + 10;
        glVertex2f(x, y);
    }

    glVertex2f(400, 0);
    glEnd();

    glPopMatrix();
}

// Draw an exquisite birthday cake (luxurious multi-layer decoration)
void drawCake(float x, float y) {
    const float cakeWidth = 160.0f;
    const float cakeHeight = 120.0f;

    glPushMatrix();

    // === Bottom layer of cake (dark pink with gradient effect) ===
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glBegin(GL_QUADS);
    glColor3ub(242, 182, 192);
    glVertex2f(x, y);
    glVertex2f(x, y + cakeHeight);
    glColor3ub(255, 200, 210);
    glVertex2f(x + cakeWidth, y + cakeHeight);
    glVertex2f(x + cakeWidth, y);
    glEnd();
    glDisable(GL_BLEND);

    // === Middle layer of cake (light pink) ===
    glColor3ub(255, 210, 220);
    glBegin(GL_QUADS);
    glVertex2f(x + 20, y + cakeHeight * 0.4f);
    glVertex2f(x + 20, y + cakeHeight * 0.8f);
    glVertex2f(x + cakeWidth - 20, y + cakeHeight * 0.8f);
    glVertex2f(x + cakeWidth - 20, y + cakeHeight * 0.4f);
    glEnd();

    // === Top layer of cake (white cream layer) ===
    glColor3ub(255, 250, 245);
    glBegin(GL_QUADS);
    glVertex2f(x + 40, y + cakeHeight * 0.8f);
    glVertex2f(x + 40, y + cakeHeight * 0.95f);
    glVertex2f(x + cakeWidth - 40, y + cakeHeight * 0.95f);
    glVertex2f(x + cakeWidth - 40, y + cakeHeight * 0.8f);
    glEnd();

    // === Decorative lines (chocolate) ===
    glColor3ub(139, 90, 60);
    glLineWidth(3.0f);
    glBegin(GL_LINES);
    glVertex2f(x, y + cakeHeight * 0.4f);
    glVertex2f(x + cakeWidth, y + cakeHeight * 0.4f);
    glVertex2f(x + 20, y + cakeHeight * 0.8f);
    glVertex2f(x + cakeWidth - 20, y + cakeHeight * 0.8f);
    glEnd();

    glColor3ub(160, 110, 80);
    glLineWidth(2.0f);
    glBegin(GL_LINE_STRIP);
    for (int i = 0; i <= 20; i++) {
        float waveX = x + (cakeWidth * i / 20.0f);
        float waveY = y + cakeHeight * 0.2f + 5.0f * sin(i * PI / 3.0f);
        glVertex2f(waveX, waveY);
    }
    glEnd();

    // === Strawberry Decoration (Red with Green Leaves) ===
    for (int i = 0; i < 8; i++) {
        float strawberryX = x + 30 + (i * 17);
        float strawberryY = y + cakeHeight * 0.6f;

        glColor3ub(220, 20, 60);
        drawCircle(strawberryX, strawberryY, 4.5f, 20);
        
        glColor3ub(255, 215, 0);
        drawCircle(strawberryX - 1, strawberryY + 1, 0.5f, 8);
        drawCircle(strawberryX + 1, strawberryY, 0.5f, 8);
        
        glColor3ub(34, 139, 34);
        glBegin(GL_TRIANGLES);
        glVertex2f(strawberryX, strawberryY + 4.5f);
        glVertex2f(strawberryX - 2, strawberryY + 6);
        glVertex2f(strawberryX + 2, strawberryY + 6);
        glEnd();
    }
    
    glColor3ub(75, 0, 130);
    for (int i = 0; i < 6; i++) {
        float blueberryX = x + 40 + (i * 20);
        float blueberryY = y + cakeHeight * 0.5f;
        drawCircle(blueberryX, blueberryY, 3.0f, 20);

        glColor3ub(200, 200, 255);
        drawCircle(blueberryX, blueberryY + 2, 0.8f, 8);
        glColor3ub(75, 0, 130);
    }

    glColor3ub(255, 215, 0);
    for (int i = 0; i < 15; i++) {
        float pearlX = x + 15 + (i * 10);
        float pearlY = y + cakeHeight * 0.3f;
        drawCircle(pearlX, pearlY, 1.5f, 12);
    }

    // === Candles (three colored candles) ===
    float candlePositions[3] = { 0.35f, 0.5f, 0.65f };
    int candleColors[3][3] = {
        {255, 140, 130}, 
        {130, 200, 255}, 
        {255, 220, 130}  
    };

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    for (int c = 0; c < 3; c++) {
        float candleX = x + cakeWidth * candlePositions[c] - 8;
        float candleTop = y + cakeHeight + 35.0f;

        
        glBegin(GL_QUADS);
        glColor3ub(candleColors[c][0], candleColors[c][1], candleColors[c][2]);
        glVertex2f(candleX, candleTop);
        glVertex2f(candleX + 16, candleTop);
        glColor3ub(candleColors[c][0] - 30, candleColors[c][1] - 30, candleColors[c][2] - 30);
        glVertex2f(candleX + 16, y + cakeHeight);
        glVertex2f(candleX, y + cakeHeight);
        glEnd();

        
        glColor3ub(255, 255, 255);
        glLineWidth(1.5f);
        glBegin(GL_LINES);
        glVertex2f(candleX + 8, y + cakeHeight + 10);
        glVertex2f(candleX + 8, y + cakeHeight + 25);
        glEnd();

        
        glColor3ub(50, 50, 50);
        glBegin(GL_LINES);
        glVertex2f(candleX + 8, candleTop);
        glVertex2f(candleX + 8, candleTop + 8);
        glEnd();

        
        glBegin(GL_LINE_STRIP);
        glColor4f(1.0f, 0.6f, 0.2f, 0.6f);
        for (int i = 0; i < 100; i++) {
            float t = (float)i / 100.0f * (2.0f * PI);
            float fx = 12.0f * sin(5 * t + PI / 2);
            float fy = 10.0f * sin(4 * t);
            glVertex2f(fx + candleX + 8, fy + candleTop + 15);
        }
        glEnd();

        
        glBegin(GL_LINE_STRIP);
        glColor4f(1.0f, 1.0f, 0.0f, 0.8f);
        for (int i = 0; i < 100; i++) {
            float t = (float)i / 100.0f * (2.0f * PI);
            float fx = 8.0f * sin(5 * t + PI / 2);
            float fy = 7.0f * sin(4 * t);
            glVertex2f(fx + candleX + 8, fy + candleTop + 15);
        }
        glEnd();
    }
    glDisable(GL_BLEND);

    // === Buttercream decoration (top oval) ===
    const int numCreams = 12;
    for (int i = 0; i < numCreams; i++) {
        float creamX = x + cakeWidth * i / (numCreams - 1.0f);
        float creamY = y + cakeHeight;

        
        glBegin(GL_TRIANGLE_FAN);
        glColor3ub(255, 250, 240);
        glVertex2f(creamX, creamY);

        for (int k = 0; k <= 30; k++) {
            float angle = 2.0f * PI * k / 30.0f;
            float theta = PI / 4.0f;
            float ex = 12 * cos(angle);
            float ey = 7 * sin(angle);
            float rotatedX = ex * cos(theta) - ey * sin(theta);
            float rotatedY = ex * sin(theta) + ey * cos(theta);
            glColor3ub(255, 255, 255);
            glVertex2f(rotatedX + creamX, rotatedY + creamY);
        }
        glEnd();

        
        if (i % 2 == 0) {
            glColor3ub(220, 20, 60);
            drawCircle(creamX, creamY + 9, 3.5f, 20);
            
            glColor3ub(255, 100, 120);
            drawCircle(creamX - 1, creamY + 10, 1.0f, 12);
        }
        else {
            glColor3ub(101, 67, 33);
            drawCircle(creamX, creamY + 9, 3.0f, 20);
        }
    }

    // === Bottom decorative border (multi-layer gold) ===
    glColor3ub(255, 215, 0);
    glLineWidth(5.0f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(x - 2, y - 2);
    glVertex2f(x - 2, y + cakeHeight + 2);
    glVertex2f(x + cakeWidth + 2, y + cakeHeight + 2);
    glVertex2f(x + cakeWidth + 2, y - 2);
    glEnd();

    
    glColor3ub(218, 165, 32);
    glLineWidth(2.0f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(x + 2, y + 2);
    glVertex2f(x + 2, y + cakeHeight - 2);
    glVertex2f(x + cakeWidth - 2, y + cakeHeight - 2);
    glVertex2f(x + cakeWidth - 2, y + 2);
    glEnd();

    // === Star decoration (golden twinkling star) ===
    glColor3ub(255, 223, 0);
    float starPositions[5][2] = {
        {x + 15, y + cakeHeight * 0.7f},
        {x + cakeWidth - 15, y + cakeHeight * 0.65f},
        {x + 50, y + cakeHeight * 0.85f},
        {x + cakeWidth - 50, y + cakeHeight * 0.88f},
        {x + cakeWidth * 0.5f, y + cakeHeight * 0.45f}
    };

    for (int i = 0; i < 5; i++) {
        float starX = starPositions[i][0];
        float starY = starPositions[i][1];

        // Draw a five-pointed star
        glBegin(GL_TRIANGLE_FAN);
        glVertex2f(starX, starY);
        for (int j = 0; j <= 10; j++) {
            float angle = j * PI / 5.0f - PI / 2.0f;
            float radius = (j % 2 == 0) ? 4.0f : 2.0f;
            glVertex2f(starX + radius * cos(angle), starY + radius * sin(angle));
        }
        glEnd();
    }

    glPopMatrix();
}

void updateCakePosition() {
    if (cakeMovingUp) {
        cakeY += cakeVelocity;
        if (cakeY >= 200.0f) cakeMovingUp = false;
    }
    else {
        cakeY -= cakeVelocity;
        if (cakeY <= 150.0f) cakeMovingUp = true;
    }
}

// Spawn a balloon
void spawnBalloon() {
    Balloon balloon;
    balloon.x = rand() % windowWidth;
    balloon.y = 0.0f;
    balloon.exploded = false;
    balloons.push_back(balloon);
}

// Generate confetti for exploding balloons (with lifecycle)
void generateConfetti(Balloon& balloon) {
    for (int i = 0; i < 20; i++) {
        Confetti piece;
        piece.x = balloon.x + (rand() % 50 - 25);
        piece.y = balloon.y + (rand() % 20 - 10);
        piece.size = (rand() % 5 + 2);
        piece.fallSpeed = (rand() % 3 + 1) * 0.1f;
        piece.color[0] = (rand() % 100) / 100.0f;
        piece.color[1] = (rand() % 100) / 100.0f;
        piece.color[2] = (rand() % 100) / 100.0f;
        piece.lifeTime = confettiLifeTime; 
        balloon.confetti.push_back(piece);
    }
}

// Updated all balloons and confetti (the confetti will disappear after a certain time)
void updateBalloons() {
    for (auto& balloon : balloons) {
        if (!balloon.exploded) {
            balloon.y += floatSpeed;
            balloon.x += swaySpeed * sin(balloon.y / 15.0f) * 3;

            if (balloon.y >= maxHeight) {
                balloon.exploded = true;
                generateConfetti(balloon);
            }
        }
        else {
            
            for (auto it = balloon.confetti.begin(); it != balloon.confetti.end(); ) {
                it->y -= it->fallSpeed;
                it->x += (rand() % 3 - 1) * 0.5f;
                it->lifeTime--;

                
                if (it->lifeTime <= 0 || it->y < 0) {
                    it = balloon.confetti.erase(it);
                }
                else {
                    ++it;
                }
            }
        }
    }

    
    balloons.erase(
        std::remove_if(balloons.begin(), balloons.end(),
            [](const Balloon& b) { return b.exploded && b.confetti.empty(); }),
        balloons.end()
    );
}

// Draw beautifully decorated balloons and confetti
void renderBalloons() {
    for (const auto& balloon : balloons) {
        if (!balloon.exploded) {
            glPushMatrix();
            glTranslatef(balloon.x, balloon.y, 0.0f);

            
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glColor4f(0.0f, 0.0f, 0.0f, 0.2f);
            glBegin(GL_TRIANGLE_FAN);
            for (int angle = 0; angle <= 360; angle += 10) {
                float rad = angle * (PI / 180.0f);
                float ellipseX = 15.5f * cos(rad) + 2;
                float ellipseY = 20.5f * sin(rad) - 2;
                glVertex2f(ellipseX, ellipseY);
            }
            glEnd();

            // === Balloon body (gradient color) ===
            glBegin(GL_TRIANGLE_FAN);
            glColor3ub(255, 150, 200); 
            glVertex2f(0.0f, 0.0f);
            for (int angle = 0; angle <= 360; angle += 10) {
                float rad = angle * (PI / 180.0f);
                float ellipseX = 15.0f * cos(rad);
                float ellipseY = 20.0f * sin(rad);
                glColor3ub(255, 100, 170); 
                glVertex2f(ellipseX, ellipseY);
            }
            glEnd();

            // === Balloon highlight (upper left corner) ===
            glColor4ub(255, 255, 255, 180);
            glBegin(GL_TRIANGLE_FAN);
            glVertex2f(-4.0f, 6.0f);
            for (int angle = 0; angle <= 360; angle += 15) {
                float rad = angle * (PI / 180.0f);
                glVertex2f(-4.0f + 4.0f * cos(rad), 6.0f + 5.0f * sin(rad));
            }
            glEnd();

            // === Small highlight of balloon ===
            glColor4ub(255, 255, 255, 150);
            drawCircle(-6.0f, 8.0f, 1.5f, 12);
            drawCircle(5.0f, 5.0f, 1.0f, 10);

            // === Balloon Decorative Stripes ===
            glColor4ub(255, 255, 255, 100);
            glLineWidth(1.5f);
            for (int i = 0; i < 3; i++) {
                glBegin(GL_LINE_STRIP);
                for (float angle = -60; angle <= 60; angle += 10) {
                    float rad = (angle + i * 45) * PI / 180.0f;
                    float radius = 12.0f + i * 2.0f;
                    glVertex2f(radius * sin(rad), radius * cos(rad) * 1.2f);
                }
                glEnd();
            }

            // === Balloon Bottom Knot ===
            glColor3ub(220, 90, 150);
            glBegin(GL_TRIANGLE_FAN);
            glVertex2f(0.0f, -20.0f);
            glVertex2f(-3.5f, -24.0f);
            glVertex2f(-1.5f, -22.0f);
            glVertex2f(0.0f, -23.5f);
            glVertex2f(1.5f, -22.0f);
            glVertex2f(3.5f, -24.0f);
            glEnd();

            
            glColor4ub(255, 180, 210, 150);
            glBegin(GL_TRIANGLES);
            glVertex2f(-2.0f, -21.0f);
            glVertex2f(-0.5f, -21.5f);
            glVertex2f(-1.0f, -20.5f);
            glEnd();

            glDisable(GL_BLEND);
            glPopMatrix();

            // === Balloon line (with wave effect) ===
            glColor3ub(180, 180, 180);
            glLineWidth(1.5f);
            glBegin(GL_LINE_STRIP);
            for (float i = 0; i <= 30; i += 2) {
                float stringY = balloon.y - 20.0f - i;
                float stringX = balloon.x + 1.5f * sin(i * 0.3f + balloon.y * 0.05f);
                glVertex2f(stringX, stringY);
            }
            glEnd();

            // === Decorative Star (surrounding the balloon) ===
            glColor4ub(255, 255, 0, 200);
            for (int i = 0; i < 3; i++) {
                float starAngle = (balloon.y * 0.02f + i * 2.0f);
                float starX = balloon.x + 25 * cos(starAngle);
                float starY = balloon.y + 20 * sin(starAngle);

                
                glBegin(GL_TRIANGLE_FAN);
                glVertex2f(starX, starY);
                for (int j = 0; j <= 8; j++) {
                    float a = j * PI / 4.0f;
                    float r = (j % 2 == 0) ? 2.5f : 1.2f;
                    glVertex2f(starX + r * cos(a), starY + r * sin(a));
                }
                glEnd();
            }

        }
        else {
            // === Draw colored paper (enhanced effect) ===
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            for (const auto& piece : balloon.confetti) {
                
                float rotation = piece.x * 0.1f + piece.y * 0.05f;

                glPushMatrix();
                glTranslatef(piece.x, piece.y, 0.0f);
                glRotatef(rotation * 180.0f / PI, 0.0f, 0.0f, 1.0f);

                
                glColor3fv(piece.color);
                glBegin(GL_QUADS);
                glVertex2f(-piece.size / 2, -piece.size / 2);
                glVertex2f(piece.size / 2, -piece.size / 2);
                glVertex2f(piece.size / 2, piece.size / 2);
                glVertex2f(-piece.size / 2, piece.size / 2);
                glEnd();

                
                glColor4f(1.0f, 1.0f, 1.0f, 0.5f);
                glBegin(GL_TRIANGLES);
                glVertex2f(-piece.size / 4, piece.size / 4);
                glVertex2f(piece.size / 4, piece.size / 4);
                glVertex2f(0.0f, 0.0f);
                glEnd();

                glPopMatrix();
            }
            glDisable(GL_BLEND);
        }
    }
}

// Create a small firework explosion effect (colored particles)
void createFireworkBurst(float x, float y) {
    FireworkBurst burst;
    burst.x = x;
    burst.y = y;
    burst.active = true;

    
    int numParticles = 30 + rand() % 20;
    for (int i = 0; i < numParticles; i++) {
        Firework particle;
        float angle = (float)i / numParticles * 2.0f * PI;
        float speed = 2.0f + (rand() % 100) / 50.0f;

        particle.x = x;
        particle.y = y;
        particle.vx = cos(angle) * speed;
        particle.vy = sin(angle) * speed;
        particle.lifeTime = 80 + rand() % 40; 
        particle.size = 2.0f + (rand() % 3);

        
        particle.color[0] = 0.5f + (rand() % 50) / 100.0f;
        particle.color[1] = 0.5f + (rand() % 50) / 100.0f;
        particle.color[2] = 0.5f + (rand() % 50) / 100.0f;

        burst.particles.push_back(particle);
    }

    fireworkBursts.push_back(burst);
}

// Create a big firework explosion effect (colored particles)
void createBigFireworkBurst(float x, float y) {
    FireworkBurst burst;
    burst.x = x;
    burst.y = y;
    burst.active = true;

    // Generate 100-150 particles
    int numParticles = 100 + rand() % 50;

    // Randomly select gold or silver theme
    bool isGold = (rand() % 2 == 0);

    for (int i = 0; i < numParticles; i++) {
        Firework particle;
        float angle = (float)i / numParticles * 2.0f * PI;
        float speed = 3.0f + (rand() % 150) / 50.0f; 

        particle.x = x;
        particle.y = y;
        particle.vx = cos(angle) * speed;
        particle.vy = sin(angle) * speed;
        particle.lifeTime = 120 + rand() % 60; // 120-180 frames, longer life
        particle.size = 3.0f + (rand() % 4); // Larger particles

        // Gold or Silver
        if (isGold) {
            // Gold (golden, orange-gold)
            particle.color[0] = 0.8f + (rand() % 20) / 100.0f; 
            particle.color[1] = 0.6f + (rand() % 30) / 100.0f; 
            particle.color[2] = 0.0f + (rand() % 20) / 100.0f; 
        }
        else {
            // Silver (silver white, blue white)
            float brightness = 0.7f + (rand() % 30) / 100.0f;
            particle.color[0] = brightness;
            particle.color[1] = brightness;
            particle.color[2] = 0.8f + (rand() % 20) / 100.0f; 
        }

        burst.particles.push_back(particle);
    }

    fireworkBursts.push_back(burst);
}

// Update all small fireworks
void updateFireworks() {
    for (auto& burst : fireworkBursts) {
        if (burst.active) {
            for (auto it = burst.particles.begin(); it != burst.particles.end(); ) {
                // Update location
                it->x += it->vx;
                it->y += it->vy;

                // Apply gravity
                it->vy -= 0.1f;

                // Reduce speed (air resistance)
                it->vx *= 0.98f;
                it->vy *= 0.98f;

                // Reduce life cycle
                it->lifeTime--;

                // Remove dead particles
                if (it->lifeTime <= 0) {
                    it = burst.particles.erase(it);
                }
                else {
                    ++it;
                }
            }

            // If all particles disappear, mark them as inactive
            if (burst.particles.empty()) {
                burst.active = false;
            }
        }
    }

    // Remove inactive fireworks
    fireworkBursts.erase(
        std::remove_if(fireworkBursts.begin(), fireworkBursts.end(),
            [](const FireworkBurst& b) { return !b.active; }),
        fireworkBursts.end()
    );
}

// Draw all the small fireworks
void renderFireworks() {
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    for (const auto& burst : fireworkBursts) {
        for (const auto& particle : burst.particles) {
            
            float alpha = (float)particle.lifeTime / 120.0f;
            glColor4f(particle.color[0], particle.color[1], particle.color[2], alpha);

            
            drawCircle(particle.x, particle.y, particle.size, 8);
        }
    }

    glDisable(GL_BLEND);
}


/**
 * @brief Draw a cartoon bird (original size)
 */
void drawBird() {
    glPushMatrix();

    // Move to the bird's position
    glTranslatef(birdX, birdY, 0.0f);

    // 1. Body (large white oval)
    glColor3f(0.98f, 0.98f, 0.98f);
    drawEllipse(0.0f, 10.0f, 45.0f, 50.0f, 100);

    // 2. T-shirt (blue RGB(38,75,254))
    const float blue_r = 38.0f / 255.0f;
    const float blue_g = 75.0f / 255.0f;
    const float blue_b = 254.0f / 255.0f;

    glColor3f(blue_r, blue_g, blue_b);
    drawEllipse(0.0f, -15.0f, 48.0f, 25.0f, 100);  // T-shirt body
    drawCircle(-40.0f, -5.0f, 10.0f, 50);  // Left sleeve
    drawCircle(40.0f, -5.0f, 10.0f, 50);   //Right sleeve

    // 3. Legs and feet (orange)
    glColor3f(1.0f, 0.65f, 0.0f);
    float leg_top = -38.0f;
    float leg_bottom = -60.0f;

    // Left leg and right leg
    glRectf(-15.0f, leg_top, -10.0f, leg_bottom);
    glRectf(10.0f, leg_top, 15.0f, leg_bottom);

    // Small rectangle inside the foot
    glRectf(-13.0f, leg_top - 10.0f, -11.0f, leg_bottom + 10.0f);
    glRectf(11.0f, leg_top - 10.0f, 13.0f, leg_bottom + 10.0f);

    // 4. Facial Features
    // Cheeks (Pink)
    glColor3f(1.0f, 0.7f, 0.75f);
    drawCircle(-25.0f, 10.0f, 8.0f, 50);
    drawCircle(25.0f, 10.0f, 8.0f, 50);

    // Eyes (black)
    glColor3f(0.0f, 0.0f, 0.0f);
    drawCircle(-10.0f, 25.0f, 4.0f, 50);
    drawCircle(10.0f, 25.0f, 4.0f, 50);

    // Bird Beak (Orange)
    glColor3f(1.0f, 0.65f, 0.0f);
    glBegin(GL_TRIANGLES);
    glVertex2f(-5.0f, 18.0f);
    glVertex2f(5.0f, 18.0f);
    glVertex2f(0.0f, 10.0f);
    glEnd();

    // 5. Hair on the top of the head (white)
    glColor3f(1.0f, 1.0f, 1.0f);
    glPushMatrix();
    glTranslatef(5.0f, 58.0f, 0.0f);
    glRotatef(-20.0f, 0.0f, 0.0f, 1.0f);
    drawEllipse(0.0f, 0.0f, 5.0f, 12.0f, 50);
    glPopMatrix();

    glPopMatrix();
}

// ========== Greeting card related functions ==========

/**
 * @brief Draw a beautifully decorated envelope (with love and floating animation)
 */
void drawEnvelope(float x, float enveY) {
    float y = enveY + (sin(++enveTime * PI / 50.0f) + 1.0f) * 10.0f; 
    float width = 80;
    float height = 48;

    // === Twinkling star decoration (surround effect) ===
    glColor3ub(255, 223, 0);
    float starTime = enveTime * 0.1f;
    for (int i = 0; i < 4; i++) {
        float angle = (i * PI / 2.0f) + starTime;
        float starX = x + width * 0.5f + 50 * cos(angle);
        float starY = y + height * 0.5f + 40 * sin(angle);
        float starSize = 3.0f + 1.5f * sin(starTime * 2 + i);

        glBegin(GL_TRIANGLE_FAN);
        glVertex2f(starX, starY);
        for (int j = 0; j <= 10; j++) {
            float a = j * PI / 5.0f - PI / 2.0f;
            float r = (j % 2 == 0) ? starSize : starSize * 0.5f;
            glVertex2f(starX + r * cos(a), starY + r * sin(a));
        }
        glEnd();
    }

    // === Prompt text (with dynamic effects) ===
    float textPulse = 1.0f + 0.1f * sin(enveTime * 0.15f);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4ub(255, 215, 0, 100);
    glRasterPos2f(x - 6, y + height + 30);
    glutBitmapString(GLUT_BITMAP_HELVETICA_18, (const unsigned char*)"Press [G]");
    glDisable(GL_BLEND);

    // Text Shadow
    glColor3ub(150, 150, 150);
    glRasterPos2f(x - 4, y + height + 32);
    glutBitmapString(GLUT_BITMAP_HELVETICA_18, (const unsigned char*)"Press [G]");
    glColor3ub(255, 20, 60);
    glRasterPos2f(x - 5, y + height + 31);
    glutBitmapString(GLUT_BITMAP_HELVETICA_18, (const unsigned char*)"Press [G]");

    // === Envelope Shadow ===
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.0f, 0.0f, 0.0f, 0.3f);
    glBegin(GL_POLYGON);
    glVertex2f(x + 2, y - 2);
    glVertex2f(x + width + 2, y - 2);
    glVertex2f(x + width + 2, y + height - 2);
    glVertex2f(x + width / 2 + 2, y + height + 18);
    glVertex2f(x + 2, y + height - 2);
    glEnd();
    glDisable(GL_BLEND);

    // === Letter Paper (Light Yellow with Pattern) ===
    glBegin(GL_POLYGON);
    glColor3ub(255, 250, 205);
    glVertex2f(x + 5, y + 5);
    glVertex2f(x + width - 5, y + 5);
    glVertex2f(x + width - 5, y + height + 25);
    glVertex2f(x + 5, y + height + 25);
    glEnd();

    // Letter paper lace decoration
    glColor3ub(255, 215, 0);
    for (int i = 0; i < 8; i++) {
        float flowerX = x + 10 + i * 8;
        float flowerY = y + height + 24;
        drawCircle(flowerX, flowerY, 1.5f, 8);
    }

    // horizontal lines on letter paper
    glLineWidth(1.2f);
    glColor3ub(200, 180, 150);
    glBegin(GL_LINES);
    glVertex2f(x + 12, y + height + 20);
    glVertex2f(x + width - 12, y + height + 20);
    glVertex2f(x + 12, y + height + 16);
    glVertex2f(x + width - 12, y + height + 16);
    glVertex2f(x + 12, y + height + 12);
    glVertex2f(x + width - 12, y + height + 12);
    glEnd();

    // === Envelope body (gradient pink) ===
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glBegin(GL_POLYGON);
    glColor3ub(255, 182, 193); 
    glVertex2f(x, y);
    glVertex2f(x + width, y);
    glColor3ub(255, 240, 245); 
    glVertex2f(x + width, y + height);
    glVertex2f(x + width / 2, y + height + 20);
    glVertex2f(x, y + height);
    glEnd();
    glDisable(GL_BLEND);

    // === Decorative border (gold) ===
    glColor3ub(255, 215, 0);
    glLineWidth(2.5f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(x, y);
    glVertex2f(x + width, y);
    glVertex2f(x + width, y + height);
    glVertex2f(x + width / 2, y + height + 20);
    glVertex2f(x, y + height);
    glEnd();

    // === 信封内部（渐变灰色） ===
    glBegin(GL_POLYGON);
    glColor3ub(240, 230, 230);
    glVertex2f(x + 5, y + 5);
    glVertex2f(x + width - 5, y + 5);
    glVertex2f(x + width - 5, y + height - 5);
    glVertex2f(x + 5, y + height - 5);
    glEnd();

    // Draw a love heart
    float heartX = x + width / 2;
    float heartY = y + height / 2;
    float radius = 6.0f;
    glColor3f(1.0f, 0.0f, 0.0f); 

    // Left semicircle
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(heartX - radius / 2 - 5, heartY);
    for (int i = 0; i <= 180; i++) {
        float angle = i * PI / 180.0f;
        glVertex2f(heartX - radius / 2 + cos(angle) * radius, heartY + sin(angle) * radius);
    }
    glEnd();

    // Right semicircle
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(heartX + radius / 2 + 5, heartY);
    for (int i = 0; i <= 180; i++) {
        float angle = i * PI / 180.0f;
        glVertex2f(heartX + radius / 2 + cos(angle) * radius, heartY + sin(angle) * radius);
    }
    glEnd();

    // Bottom triangle
    glBegin(GL_TRIANGLES);
    glVertex2f(heartX - radius - 4, heartY);
    glVertex2f(heartX + radius + 4, heartY);
    glVertex2f(heartX, heartY - radius * 1.5f);
    glEnd();

    // === Stamp decoration (upper right corner) ===
    float stampX = x + width - 18;
    float stampY = y + height - 10;

    // Stamp border (perforation effect)
    glColor3ub(255, 255, 255);
    glBegin(GL_QUADS);
    glVertex2f(stampX, stampY);
    glVertex2f(stampX + 16, stampY);
    glVertex2f(stampX + 16, stampY + 20);
    glVertex2f(stampX, stampY + 20);
    glEnd();

    // Stamp content (small flower pattern)
    glColor3ub(255, 105, 180);
    drawCircle(stampX + 8, stampY + 10, 5.0f, 20);

    glColor3ub(255, 255, 255);
    for (int i = 0; i < 6; i++) {
        float angle = i * PI / 3.0f;
        drawCircle(stampX + 8 + 4 * cos(angle), stampY + 10 + 4 * sin(angle), 1.5f, 12);
    }

    glColor3ub(200, 200, 200);
    for (int i = 0; i < 5; i++) {
        drawCircle(stampX + i * 4, stampY, 1.0f, 8);
        drawCircle(stampX + i * 4, stampY + 20, 1.0f, 8);
        if (i < 6) {
            drawCircle(stampX, stampY + i * 4, 1.0f, 8);
            drawCircle(stampX + 16, stampY + i * 4, 1.0f, 8);
        }
    }

    // === Postmark/Seal (lower right corner) ===
    float sealX = x + width - 25;
    float sealY = y + 15;

    // Outer circle of circular seal
    glColor4ub(220, 20, 60, 180);
    glLineWidth(2.0f);
    glBegin(GL_LINE_LOOP);
    for (int i = 0; i <= 360; i += 10) {
        float angle = i * PI / 180.0f;
        glVertex2f(sealX + 12 * cos(angle), sealY + 12 * sin(angle));
    }
    glEnd();

    // Inner circle of the seal
    glBegin(GL_LINE_LOOP);
    for (int i = 0; i <= 360; i += 10) {
        float angle = i * PI / 180.0f;
        glVertex2f(sealX + 8 * cos(angle), sealY + 8 * sin(angle));
    }
    glEnd();

    // Star in the center of the stamp
    glBegin(GL_LINE_LOOP);
    for (int i = 0; i <= 10; i++) {
        float angle = i * PI / 5.0f - PI / 2.0f;
        float r = (i % 2 == 0) ? 5.0f : 2.5f;
        glVertex2f(sealX + r * cos(angle), sealY + r * sin(angle));
    }
    glEnd();

    // === Decorative ribbon (lower left corner) ===
    glColor3ub(255, 192, 203);
    glLineWidth(3.5f);
    glBegin(GL_LINE_STRIP);
    for (float i = 0; i <= 1.0f; i += 0.1f) {
        float ribbonX = x + i * 25;
        float ribbonY = y + 8 + 4 * sin(i * PI * 3);
        glVertex2f(ribbonX, ribbonY);
    }
    glEnd();

    // Ribbon Bow
    glColor3ub(255, 182, 193);
    drawCircle(x + 5, y + 8, 3.0f, 16);
    drawCircle(x + 12, y + 8, 3.0f, 16);

    // === Glitter Decoration ===
    glColor4ub(255, 255, 255, 200);
    float sparkleTime = enveTime * 0.2f;
    for (int i = 0; i < 3; i++) {
        float sparkX = x + 20 + i * 20 + 5 * sin(sparkleTime + i);
        float sparkY = y + 25 + 3 * cos(sparkleTime * 1.5f + i);
        float sparkSize = 1.5f + 0.8f * sin(sparkleTime * 2 + i);
        drawCircle(sparkX, sparkY, sparkSize, 8);
    }
}

/**
 * @brief Draw birthday greeting text
 */
void drawBirthdayText() {
    
    glEnable(GL_BLEND); // Translucent black
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glBegin(GL_QUADS);
    glColor4ub(0, 0, 0, 100); 
    glVertex2f(200, textY + 30);
    glVertex2f(800, textY + 30);
    glVertex2f(800, textY - 70);
    glVertex2f(200, textY - 70);
    glEnd();

    // Main title
    glColor3f(1.0f, 0.8f, 0.9f); 
    glRasterPos2f(270, textY);
    glutBitmapString(GLUT_BITMAP_TIMES_ROMAN_24, (const unsigned char*)"HAPPY 20th BIRTHDAY TO XJTLU!");

    // Subtitle - XJTLU slogan
    glColor3f(1.0f, 1.0f, 1.0f); 
    glRasterPos2f(280, textY - 40);
    glutBitmapString(GLUT_BITMAP_HELVETICA_18, (const unsigned char*)"Light and Wings!!! (*^_^*)");

    glDisable(GL_BLEND);
}

/**
 * @brief Update blessing text position (falling animation)
 */
void updateBirthdayText() {
    if (textY > 360) {
        textY -= 1.0f;
    }
    else {
        textY = 360;
    }
}

void drawRestartMessage() {
    // Background semi-transparent black frame (reduced width)
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glBegin(GL_QUADS);
    glColor4ub(0, 0, 0, 200); 
    glVertex2f(340, 425);
    glVertex2f(660, 425);
    glVertex2f(660, 390);
    glVertex2f(340, 390);
    glEnd();

    // prompt text
    glColor3ub(255, 178, 132); 
    glRasterPos2f(360, 402);
    glutBitmapString(GLUT_BITMAP_TIMES_ROMAN_24, (const unsigned char*)"Oops.. Let's try again!");

    glDisable(GL_BLEND);
}


/**
* @brief Draws help information in the upper left corner
*/
void drawHelpInfo() {
    // Set the text color to eye-catching green
    glColor3ub(0, 255, 0);

    // Title
    glRasterPos2f(20, 570);
    glutBitmapString(GLUT_BITMAP_HELVETICA_18, (const unsigned char*)"Help Info");

    // Control instructions
    glColor3ub(0, 255, 0);
    glRasterPos2f(20, 545);
    glutBitmapString(GLUT_BITMAP_HELVETICA_18, (const unsigned char*)"Use WASD to move");

    glRasterPos2f(20, 530);
    glutBitmapString(GLUT_BITMAP_HELVETICA_18, (const unsigned char*)"W to jump");

    glRasterPos2f(20, 515);
    glutBitmapString(GLUT_BITMAP_HELVETICA_18, (const unsigned char*)"If not respond, please click shift first");

    glRasterPos2f(20, 500);
    glutBitmapString(GLUT_BITMAP_HELVETICA_18, (const unsigned char*)"Press Q to quit the game");
}

/**
* @brief Update the reboot reminder timer
*/
void updateRestartMessage() {
    if (showRestartMsg) {
        restartMsgTimer++;
        if (restartMsgTimer >= restartMsgDuration) {
            showRestartMsg = false;
            restartMsgTimer = 0;
        }
    }
}

// screen shake effect variables
void shake() {
    if (shakeScreen) {
        int currentTime = glutGet(GLUT_ELAPSED_TIME);
        if (currentTime - shakeStartTime < shakeDuration) {
            glLoadIdentity(); 
            glTranslatef(cameraX, cameraY, 0); // Reset the camera position
            
            float offsetX = (rand() % (int)(shakeIntensity * 2)) - shakeIntensity;
            float offsetY = (rand() % (int)(shakeIntensity * 2)) - shakeIntensity;
            
            glTranslatef(offsetX, offsetY, 0);
        }
        else {
            shakeScreen = false;  // 停止震动
            
            glLoadIdentity(); 
            glTranslatef(cameraX, cameraY, 0); // Reset the camera position
        }
    }
    else {
        glLoadIdentity(); 
        glTranslatef(cameraX, cameraY, 0); 
    }
}

/**
 * @brief Trigger the screen shake effect
 */
void triggerShake() {
    shakeScreen = true; 
    shakeStartTime = glutGet(GLUT_ELAPSED_TIME); 
}

// ========== Game logic function ==========

/**
* @brief Returns the Y coordinate (ground height + 60) where the bird should be standing, based on its X coordinate.
*/
int getFloor(float x) {
    const int groundHeight = 50;  
    const int birdOffset = 60;    

    // First ground: 0-200
    if (x >= 0 && x < 200) return groundHeight + birdOffset;

    // River area: 200-600 (no ground, but with a moving platform)
    if (x >= 200 && x < 600) {
        // Check if we are on the moving platform
        if (x >= movingPlatform.x && x <= movingPlatform.x + movingPlatform.width) {
            return movingPlatform.y + movingPlatform.height + birdOffset;
        }
        return 0;
    }

    // The second ground: 600-last
    if (x >= 600) return groundHeight + birdOffset;

    return groundHeight + birdOffset;
}

/**
* @brief Checks if the bird has fallen into the lake
* Simplified logic: Within a water area (200-600 meters), if the bird's bottom reaches 50 meters above the water, it falls into the water.
*/
bool checkWaterCollision() {
    const float birdWidth = 96.0f;
    const float birdBottom = birdY - 60.0f; 
    const float waterSurface = 50.0f; 

    // Check if the bird is within the water range (200-600)
    if (birdX >= 200 && birdX + birdWidth <= 600) {
        // If the bottom height of the bird reaches or is lower than the water surface, it will fall into the water.
        if (birdBottom <= waterSurface) {
            return true;
        }
    }
    return false;
}

/**
* @brief Update the bird's position
*/
void updatePosition() {
    // The bird is about 96 pixels wide
    const float birdWidth = 96.0f;
    const float birdBottom = birdY - 60.0f;

    // Check if you are standing on the moving springboard
    bool wasOnPlatform = isOnPlatform;
    isOnPlatform = (birdX + birdWidth > movingPlatform.x &&
        birdX < movingPlatform.x + movingPlatform.width &&
        birdBottom >= movingPlatform.y &&
        birdBottom <= movingPlatform.y + movingPlatform.height + 5 &&
        !isJumping);

    // If standing on a springboard, move with the springboard
    if (isOnPlatform && wasOnPlatform) {
        float platformDelta = movingPlatform.x - lastPlatformX;
        birdX += platformDelta;
    }

    // Handle left and right movement
    if (moveLeft) {
        birdX -= moveSpeed;
    }
    if (moveRight) {
        birdX += moveSpeed;
    }

    // Make sure the bird does not exceed the screen boundaries
    if (birdX < 0) {
        birdX = 0;
    }
    if (birdX + birdWidth > windowWidth) {
        birdX = windowWidth - birdWidth;
    }

    // Handle jumping and gravity
    if (isJumping) {
        birdY += velocityY;
        velocityY -= gravity;
    }
    else {
        velocityY -= gravity;
        birdY += velocityY;
    }

    // Check if it is touching the ground or platform
    int floorLeft = getFloor(birdX);
    int floorRight = getFloor(birdX + birdWidth);
    int currentFloor = (floorLeft > floorRight) ? floorLeft : floorRight;

    if (birdY <= currentFloor) {
        birdY = currentFloor;
        isJumping = false;
        velocityY = 0;
    }

    // Check collision: lake, return to origin and display prompt
    if (checkWaterCollision()) {
        birdX = 50;
        birdY = 60;
        velocityY = 0;
        isJumping = false;
        isOnPlatform = false;
        // Trigger restart prompt
        showRestartMsg = true;
        restartMsgTimer = 0;
        // Trigger screen vibration effect
        triggerShake();
    }
}

/**
* @brief Keyboard press event handler
*/
void keyPress(unsigned char key, int x, int y) {
    if (key == 'a' || key == 'A') {
        moveLeft = true;   
    }
    if (key == 'd' || key == 'D') {
        moveRight = true;  
    }
    if ((key == 'w' || key == 'W') && !isJumping) {
        isJumping = true;        
        velocityY = jumpSpeed;   
    }
    if ((key == 'g' || key == 'G') && birdX > 850) {
        gotCardFlag = true;  
    }
    if (key == 'q' || key == 'Q') {
        exit(0);  
    }
}

/**
* @brief Keyboard release event handler
*/
void keyRelease(unsigned char key, int x, int y) {
    if (key == 'a' || key == 'A') {
        moveLeft = false;   
    }
    if (key == 'd' || key == 'D') {
        moveRight = false;  
    }
}

/**
* @brief Mouse click event handler (press G and click to generate small fireworks)
*/
void mouseClick(int button, int state, int x, int y) {
    if (button == GLUT_LEFT_BUTTON && state == GLUT_DOWN && gotCardFlag) {
        // Convert mouse coordinates to OpenGL coordinate system
        float glX = (float)x;
        float glY = (float)(windowHeight - y);

        // Create small fireworks at the click position
        createFireworkBurst(glX, glY);
    }
}

/**
* @brief Timer callback function for animation updates
*/
void timer(int value) {
    lastPlatformX = movingPlatform.x; //Record the springboard position
    updateMovingPlatform();     // Update the mobile springboard position
    updatePosition();           // Update the bird's position
    glutPostRedisplay();        // Refresh the window
    glutTimerFunc(16, timer, 0); // Called every 16ms (about 60fps)
}

// ========== Main display function ==========
/**
* @brief Display callback function
*/
void display() {
    glClear(GL_COLOR_BUFFER_BIT);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    // Apply screen vibration effect
    shake();

    // Draw the sky (first, as the background)
    drawSky();

    // Draw the city skyline
    drawBuildings(0 - 0.05f * birdX, 70 - 0.1f * birdY);
    drawBuildings(400 - 0.05f * birdX, 70 - 0.1f * birdY);
    drawBuildings(800 - 0.05f * birdX, 70 - 0.1f * birdY);

    // Draw the background building (adjust the Y coordinate to make it close to the ground)
    drawCB(550 - 0.25f * birdX, -120 - 0.1f * birdY, 2.0f); 

    // 绘制地面
    drawGround();
    
    // Update and draw the flowing river
    updateWaterFlow();
    drawWater();

    // Draw the moving springboard
    drawMovingPlatform();

    // Draw the cartoon bird
    drawBird();

    // Draw the envelope (displayed at the start of the game, disappears after receiving the greeting card)
    if (!gotCardFlag) {
        drawEnvelope(880, 60);
    }

    // Draw birthday greeting text (after getting the greeting card)
    if (gotCardFlag) {
        updateBirthdayText();
        drawBirthdayText();

        // Draw the cake (floating in the sky)
        updateCakePosition();
        drawCake(675, cakeY);

        // Generate a balloon every 50 frames
        balloonTimer++;
        if (balloonTimer % 50 == 0) {
            spawnBalloon();
            balloonTimer = 0;
        }

        // Generate a large firework on the left side of the sky every 180 frames
        bigFireworkTimer++;
        if (bigFireworkTimer >= bigFireworkInterval) {
            // Generates at random positions in the empty space on the left side of the sky
            float bigFireX = 100.0f + rand() % 200; 
            float bigFireY = 400.0f + rand() % 150; 
            createBigFireworkBurst(bigFireX, bigFireY);
            bigFireworkTimer = 0;
        }

        // Update and draw balloon fireworks
        updateBalloons();
        renderBalloons();

        // Create and draw small fireworks (including large fireworks generated by mouse clicks and automatically generated)
        updateFireworks();
        renderFireworks();
    }

    // 更新并绘制重启提示（掉入水中时）
    updateRestartMessage();
    if (showRestartMsg) {
        drawRestartMessage();
    }

    // Draw help information in the upper left corner
    drawHelpInfo();

    glutSwapBuffers();
}

// ========== Initialization function ==========
/**
* @brief Initialize OpenGL settings
*/
void init() {
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);

    // Enable blending mode (for translucency)
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // Set up the projection matrix
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    // Use window coordinate system: lower left corner (0,0), upper right corner (windowWidth, windowHeight)
    gluOrtho2D(0.0, windowWidth, 0.0, windowHeight);
}

// ========== Main function ==========
int main(int argc, char** argv) {
    // Initialize GLUT
    glutInit(&argc, argv);

    // Set the display mode
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB);

    // Set the window size
    glutInitWindowSize(windowWidth, windowHeight);

    // Set the window position (center)
    int screenWidth = glutGet(GLUT_SCREEN_WIDTH);
    int screenHeight = glutGet(GLUT_SCREEN_HEIGHT);
    glutInitWindowPosition((screenWidth - windowWidth) / 2,
        (screenHeight - windowHeight) / 2);

    // Create a window
    glutCreateWindow("Birthday Card - 20th Birthday of XJTLU");

    // Init a window
    init();

    // Register callback function
    glutDisplayFunc(display);       // Display callback       
    glutKeyboardFunc(keyPress);     //Keyboard pressed callback       
    glutKeyboardUpFunc(keyRelease); //Keyboard release callback      
    glutMouseFunc(mouseClick);      // Mouse click callback       
    glutTimerFunc(16, timer, 0);    // Timer callback (60fps)       

    // Enter the main loop
    glutMainLoop();

    return 0;
}