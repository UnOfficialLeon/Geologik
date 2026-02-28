// Orbit-Kamera mit sphärischen Koordinaten.
// Die Kamera kreist um einen Mittelpunkt (Terrain-Zentrum) in festem Abstand;
// Pitch und Yaw werden durch Mausbewegung gesteuert.
// Liefert View- und Projection-Matrizen für den Renderer.
#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "../core/config.h"

class Camera {
private:
    float distance;      // Radiale Distanz zum Orbitzentrum
    float angleX;        // Pitch: Neigung in Grad – begrenzt auf [−89, 89]
    float angleY;        // Yaw: Drehung um die Y-Achse in Grad
    
    float aspectRatio;   // Verwendet für die Perspektivmatrix
    float fov;           // Vertikales Sichtfeld in Grad
    float nearPlane;     // Nah-Clipping-Ebene
    float farPlane;      // Fern-Clipping-Ebene
    
public:
    

    Camera(float aspect = 1.0f)
        : distance(Config::Camera::INITIAL_DISTANCE)
        , angleX(Config::Camera::INITIAL_PITCH)
        , angleY(Config::Camera::INITIAL_YAW)
        , aspectRatio(aspect)
        , fov(Config::Camera::FOV)
        , nearPlane(Config::Camera::NEAR_PLANE)
        , farPlane(Config::Camera::FAR_PLANE)
    {}
    
    

    void zoom(float delta) {
        distance -= delta;
        if (distance < Config::Camera::MIN_DISTANCE) {
            distance = Config::Camera::MIN_DISTANCE;
        }
    }
    
    

    void rotateYaw(float delta) {
        angleY += delta;
    }
    
    

    void rotatePitch(float delta) {
        angleX += delta;
        if (angleX < Config::Camera::PITCH_MIN) angleX = Config::Camera::PITCH_MIN;
        if (angleX > Config::Camera::PITCH_MAX) angleX = Config::Camera::PITCH_MAX;
    }
    
    

    void setAspectRatio(float aspect) {
        aspectRatio = aspect;
    }
    
    

    glm::mat4 getViewMatrix() const {
        glm::mat4 view = glm::mat4(1.0f);
        
        
        view = glm::translate(view, glm::vec3(0.0f, 0.0f, -distance));
        
        
        view = glm::rotate(view, glm::radians(angleX), glm::vec3(1.0f, 0.0f, 0.0f));
        view = glm::rotate(view, glm::radians(angleY), glm::vec3(0.0f, 1.0f, 0.0f));
        
        return view;
    }
    
    

    glm::mat4 getProjectionMatrix() const {
        return glm::perspective(glm::radians(fov), aspectRatio, nearPlane, farPlane);
    }
    
    

    float getDistance() const { return distance; }
    float getPitch() const { return angleX; }
    float getYaw() const { return angleY; }
};

