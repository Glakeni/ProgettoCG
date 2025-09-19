#define GLM_ENABLE_EXPERIMENTAL

#define NANOSVG_IMPLEMENTATION	// Expands implementation
#include "../3dparty/nanosvg/src/nanosvg.h"
#define NANOSVGRAST_IMPLEMENTATION
#include "../3dparty/nanosvg/src/nanosvgrast.h"

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image.h>

#include <stb_image_write.h>

#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <string>
#include <iostream>
#include "../common/debugging.h"
#include "../common/renderable.h"
#include "../common/shaders.h"
#include "../common/simple_shapes.h"
#include "../common/carousel/carousel.h"
#include "../common/carousel/carousel_to_renderable.h"
#include "../common/carousel/carousel_loader.h"
#include <algorithm>
#include <conio.h>
#include <direct.h>
#include "../common/matrix_stack.h"
#include "../common/intersection.h"
#include "../common/trackball.h"
#include "../common/tiny_obj_loader.h"





trackball tb[2]; //array per le trackball
int curr_tb;


glm::mat4 proj; //matrice di proiezione


glm::mat4 view; //matrice di vista 

matrix_stack stack; // stack di matrici per semplificare la gestione delle trasformazioni
float scaling_factor = 1.0;
double lastX = 400, lastY = 400;
bool firstMouse = true;
glm::vec3 translation(0.f); // per eventuali spostamenti futuri della scena

// camera in stile FPS, movimento, rotazione con mouse, aggiornamento vettori
struct Camera {          
    glm::vec3 position;
    glm::vec3 front;
    glm::vec3 up;
    glm::vec3 right;
    glm::vec3 worldUp;
    float yaw;
    float pitch;
    float speed;
    float sensitivity;

    Camera() : position(0.f, 1.f, 1.5f), worldUp(0.f, 1.f, 0.f), yaw(-90.f), pitch(0.f), speed(0.0090f), sensitivity(0.1f) {
        update_camera_vectors();
    }

    void move_forward(){
        position += speed * front;
    }
    void move_up() {
        position += speed * worldUp;  // worldUp è (0,1,0)
    }


    void move_backward() { position -= speed * front; }
    void move_left() { position -= glm::normalize(glm::cross(front, up)) * speed; }
    void move_right() { position += glm::normalize(glm::cross(front, up)) * speed; }

    void process_mouse_movement(float xoffset, float yoffset) {
        xoffset *= sensitivity;
        yoffset *= sensitivity;

        yaw += xoffset;
        pitch += yoffset;

        if (pitch > 89.0f)  pitch = 89.0f;
        if (pitch < -89.0f) pitch = -89.0f;//per problemi di gimballlock

        update_camera_vectors();
    }

    glm::mat4 get_view_matrix() const{
        return glm::lookAt(position, position + front, up);
    }

private:
    void update_camera_vectors() //qui calcolo effettivamente il nuovo vettore f dove sto guardando
    { //cordinate radianti->formule sferiche->cartesiane->normalizzazione
        glm::vec3 f;
        f.x = cos(glm::radians(yaw)) * cos(glm::radians(pitch));
        f.y = sin(glm::radians(pitch));
        f.z = sin(glm::radians(yaw)) * cos(glm::radians(pitch));
        front = glm::normalize(f);
        right = glm::normalize(glm::cross(front, worldUp));
        up = glm::normalize(glm::cross(right, front));
    }
};

Camera camera;
int selected_camera = 0; // 0 = camera libera, 1–4 = cameramen

bool keys[1024] = { false };
bool debug_single_light = false;
bool useFPS = true; // true = FPS camera, false = Trackball


/* callback function del mouse viene chiamata ogni volta che si muove*/
static void cursor_position_callback(GLFWwindow* window, double xpos, double ypos)
{
    if (firstMouse) { lastX = xpos; lastY = ypos; firstMouse = false; }
    float xoffset = float(xpos - lastX);
    float yoffset = float(lastY - ypos);
    lastX = xpos;
    lastY = ypos;

    if (useFPS) {
        // Controllo camera in stile FPS
        camera.process_mouse_movement(xoffset, yoffset);
    }
    else {
        // Trackball: ruota mentre tieni premuto il tasto sinistro
        if (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS) {
            tb[curr_tb].mouse_move(proj, view, xpos, ypos);
        }
    }
}


/* callback function chiamata quando si preme un pulsante */
void mouse_button_callback(GLFWwindow* window, int button, int action, int mods)
{
    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS) {
        double xpos, ypos;
        glfwGetCursorPos(window, &xpos, &ypos);
        tb[curr_tb].mouse_press(proj, view, xpos, ypos);
    }
    else if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_RELEASE) {
        tb[curr_tb].mouse_release();
    }
}

/* callback function usata quando si usa la rotella del mouse */
void scroll_callback(GLFWwindow* window, double xoffset, double yoffset)
{
    float zoomSpeed = 0.1f; // aumentare per zoom più rapido
    camera.position += static_cast<float>(yoffset) * zoomSpeed * camera.front;
}

// funzione di callback dei tasti con gestione input continuo e gestione dei comandi istantanei usato principalmente per le camere
void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods) {
    if (key >= 0 && key < 1024) {
        if (action == GLFW_PRESS)
            keys[key] = true;
        else if (action == GLFW_RELEASE)
            keys[key] = false;
    }

    if (action == GLFW_PRESS) {
        if (key == GLFW_KEY_T) {
            useFPS = !useFPS;
            // cursore: disabilitato in FPS, normale in Trackball
            glfwSetInputMode(window, GLFW_CURSOR, useFPS ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
            std::cout << (useFPS ? "[CAM] FPS" : "[CAM] Trackball") << std::endl;
        }

        if (key == GLFW_KEY_ESCAPE) glfwSetWindowShouldClose(window, true);

        if (key == GLFW_KEY_R || key == GLFW_KEY_0) {
            camera = Camera(); // resetta camera libera
            selected_camera = 0;
        }

        if (key == GLFW_KEY_1) selected_camera = 1;
        if (key == GLFW_KEY_2) selected_camera = 2;
        if (key == GLFW_KEY_3) selected_camera = 3;
        if (key == GLFW_KEY_4) selected_camera = 4;
        if (key == GLFW_KEY_K && action == GLFW_PRESS) {
            debug_single_light = !debug_single_light;
            std::cout << "[DEBUG] Modalità singolo lampione/fari: " << (debug_single_light ? "ATTIVA" : "DISATTIVA") << std::endl;
        }


    }
}


// --- funzione per caricare un obj con tinyobjloader nel renderable---
void load_obj_to_renderable(const std::string& filename, renderable& r) {
    tinyobj::attrib_t attrib;
    std::vector<tinyobj::shape_t> shapes;
    std::vector<tinyobj::material_t> materials; 
    std::string warn, err;

    std::string base_dir = filename.substr(0, filename.find_last_of("/\\") + 1);
    bool ret = tinyobj::LoadObj(&attrib, &shapes, &materials, &warn, &err, filename.c_str(), base_dir.c_str(), true);

    if (!ret) {
        std::cerr << "Errore nel caricamento OBJ: " << filename << "\n" << err << std::endl;
        return;
    }
    std::cout << "[DEBUG] Caricamento di " << filename << std::endl;

    std::vector<float> vertices;
    std::vector<float> uvs;
    std::vector<float> normals;
    std::vector<unsigned int> indices;

    for (const auto& shape : shapes) {
        for (const auto& index : shape.mesh.indices) {
            // Posizione
            vertices.push_back(attrib.vertices[3 * index.vertex_index + 0]);
            vertices.push_back(attrib.vertices[3 * index.vertex_index + 1]);
            vertices.push_back(attrib.vertices[3 * index.vertex_index + 2]);

            // UV
            if (index.texcoord_index >= 0) {
                uvs.push_back(attrib.texcoords[2 * index.texcoord_index + 0]);
                uvs.push_back(attrib.texcoords[2 * index.texcoord_index + 1]);
            }
            else {
                uvs.push_back(0.0f); uvs.push_back(0.0f);
            }

            // Normale (OBBLIGATORIA)
            if (index.normal_index >= 0) {
                normals.push_back(attrib.normals[3 * index.normal_index + 0]);
                normals.push_back(attrib.normals[3 * index.normal_index + 1]);
                normals.push_back(attrib.normals[3 * index.normal_index + 2]);
            }
            else {
                std::cerr << "[WARN] Normale mancante nel file: la mesh potrebbe non essere illuminata correttamente!\n";
                normals.push_back(0.f); normals.push_back(1.f); normals.push_back(0.f);
            }

            indices.push_back(indices.size());
        }
    }

    // queste riempiono e creano il renderable
    r.create();
    r.add_vertex_attribute<float>(vertices.data(), vertices.size(), 0, 3); // posizione
    r.add_vertex_attribute<float>(uvs.data(), uvs.size(), 1, 2);           // UV
    r.add_vertex_attribute<float>(normals.data(), normals.size(), 2, 3);   // normale

    r.add_indices<unsigned int>(indices.data(), indices.size(), GL_TRIANGLES);
}











int main(int argc, char** argv)
{
    stbi_set_flip_vertically_on_load(true);
    race r;
    carousel_loader::load("../small_test.svg", "../terrain_256.png", r);
    for (int i = 0; i < 10; ++i)
        r.add_car();

    GLFWwindow* window;
    if (!glfwInit()) return -1;
    glfwWindowHint(GLFW_SAMPLES, 4);
    window = glfwCreateWindow(800, 800, "CarOusel", NULL, NULL);
    if (!window) {
        glfwTerminate();
        return -1;
    }
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    if (glfwRawMouseMotionSupported())
        glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);

    glfwSetCursorPosCallback(window, cursor_position_callback);
    glfwSetMouseButtonCallback(window, mouse_button_callback);
    glfwSetScrollCallback(window, scroll_callback);
    glfwSetKeyCallback(window, key_callback);
    glfwMakeContextCurrent(window);
    glewInit();
    glEnable(GL_MULTISAMPLE);
    printout_opengl_glsl_info();

    renderable fram = shape_maker::frame();
    renderable r_cube = shape_maker::cube();
    renderable r_track; r_track.create(); game_to_renderable::to_track(r, r_track);
    renderable r_terrain; r_terrain.create(); game_to_renderable::to_heightfield(r, r_terrain, 5.0f); // 5.0f = numero ripetizioni della texture
    std::cout << "VAO: " << r_terrain.vao << std::endl;
    std::cout << "Index buffer (EBO): " << r_terrain().ind << std::endl;
    std::cout << "Index count: " << r_terrain().count << std::endl;

    renderable r_trees; r_trees.create(); game_to_renderable::to_tree(r, r_trees);
    renderable r_lamps; r_lamps.create(); game_to_renderable::to_lamps(r, r_lamps);

    renderable r_lamppost;
    r_lamppost.create();
    load_obj_to_renderable("../models/lampione/streetlight.obj", r_lamppost);

    renderable r_car;
    r_car.create();
    load_obj_to_renderable("../models/auto/car.obj", r_car);

    renderable r_cameraman;
    r_cameraman.create();
    load_obj_to_renderable("../models/cameramen/Hollywood_Camera_Lamp.obj", r_cameraman);
    std::cout << "[DEBUG] r_cameraman().count = " << r_cameraman().count << std::endl;

    renderable r_tree;
    r_tree.create();
    load_obj_to_renderable("../models/tree/ItalianCypress.obj", r_tree);





    // per ognuno: carico il png-> credo id texture e binding->copio i pixel->mipmap atuomatici->set wrap e filtering-> libero ram
    // === TEXTURE: Auto ===
    GLuint car_tex_id;
    int car_w, car_h, car_ch;
    unsigned char* car_data = stbi_load("../models/auto/Car_Base_Color.png", &car_w, &car_h, &car_ch, STBI_rgb_alpha);
    if (!car_data) {
        std::cerr << "Errore caricamento Car_Base_Color.png!" << std::endl;
        return -1;
    }
    glGenTextures(1, &car_tex_id); //id texture 
    glBindTexture(GL_TEXTURE_2D, car_tex_id);// attiva la texture come corrente
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, car_w, car_h, 0, GL_RGBA, GL_UNSIGNED_BYTE, car_data); //carico i dati nella memoria video
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    stbi_image_free(car_data);



    // === TEXTURE: CAMERAMEN ===
    GLuint cameraman_tex_id;
    int cam_w, cam_h, cam_ch;
    unsigned char* cam_data = stbi_load("../models/cameramen/HollywoodLamp_Textures_COL_1k.png", &cam_w, &cam_h, &cam_ch, STBI_rgb_alpha);
    if (!cam_data) {
        std::cerr << "Errore caricamento HollywoodLamp_Textures_COL_1k.png!" << std::endl;
        return -1;
    }
    glGenTextures(1, &cameraman_tex_id);
    glBindTexture(GL_TEXTURE_2D, cameraman_tex_id);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, cam_w, cam_h, 0, GL_RGBA, GL_UNSIGNED_BYTE, cam_data);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    stbi_image_free(cam_data);


    // === TEXTURE: FATTREE ===
    GLuint tree_tex_id;
    int tree_w, tree_h, tree_ch;
    unsigned char* tree_data = stbi_load("../models/tree/ItalianCypress_Color.png", &tree_w, &tree_h, &tree_ch, STBI_rgb_alpha);

    if (!tree_data) {
        std::cerr << "Errore caricamento DefaultMaterial_BaseColor.png!" << std::endl;
        return -1;
    }
    glGenTextures(1, &tree_tex_id);
    glBindTexture(GL_TEXTURE_2D, tree_tex_id);

    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, tree_w, tree_h, 0, GL_RGBA, GL_UNSIGNED_BYTE, tree_data);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    stbi_image_free(tree_data);


    // === TEXTURE: lampione ===
    GLuint lamp_tex_id;
    int lamp_w, lamp_h, lamp_ch;
    unsigned char* lamp_data = stbi_load("../models/lampione/diffuse.png", &lamp_w, &lamp_h, &lamp_ch, STBI_rgb_alpha);
    if (!lamp_data) {
        std::cerr << "Errore caricamento diffuse.png!" << std::endl;
        return -1;
    }
    glGenTextures(1, &lamp_tex_id);
    glBindTexture(GL_TEXTURE_2D, lamp_tex_id);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, lamp_w, lamp_h, 0, GL_RGBA, GL_UNSIGNED_BYTE, lamp_data);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    stbi_image_free(lamp_data);




    // shader
    shader basic_shader;
    basic_shader.create_program("../shaders/basic.vert", "../shaders/basic.frag");
    shader shadow_shader;
    glUniform1i(basic_shader["uShadowMap"], 1);  // TEXTURE UNIT 1
    shadow_shader.create_program("../shaders/shadow_depth.vert", "../shaders/shadow_depth.frag");
    glUseProgram(basic_shader.program);


    glUniform1i(basic_shader["uShading"], 1); // usa normali interpolate (quelle da .obj)


    // Colori personalizzati per le luci
    glUniform3f(basic_shader["uSunColor"], 1.0f, 1.0f, 1.0f);      // Sole: bianco

    glUniform3f(basic_shader["uLampColor"], 1.0f, 1.0f, 1.0f);     // Lampioni: bianco
    glUniform3f(basic_shader["uCarSpotColor"], 5.0f, 5.0f, 5.0f);  // Fari auto: bianco
    glm::vec3 sunDir = glm::normalize(r.sunlight_direction());

    
    
    
    glm::vec3 pos_lampione = r.lamps()[0].pos; // prende il primo lampione
     // --- Caricamento texture tileabile per l'erbah ---
    int tex_width, tex_height, tex_channels;
    unsigned char* tex_data = stbi_load("../grass_tile.jpg", &tex_width, &tex_height, &tex_channels, STBI_rgb_alpha);
    if (!tex_data) {
        std::cerr << "Errore nel caricamento della texture!" << std::endl;
        return -1;
    }

    GLuint tex_id;
    glGenTextures(1, &tex_id);
    glBindTexture(GL_TEXTURE_2D, tex_id);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, tex_width, tex_height, 0, GL_RGBA, GL_UNSIGNED_BYTE, tex_data);
    glGenerateMipmap(GL_TEXTURE_2D);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    stbi_image_free(tex_data);


    // --- Caricamento texture della  pista ---
    int road_width, road_height, road_channels;
    unsigned char* road_data = stbi_load("../street_tile.png", &road_width, &road_height, &road_channels, STBI_rgb_alpha);
    // Filtering anisotropico per ridurre aliasing
    GLfloat aniso = 0.0f;
    glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &aniso);
    glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, aniso);

    if (!road_data) {
        std::cerr << "Errore nel caricamento della texture della pista!" << std::endl;
        return -1;
    }

    GLuint road_tex_id;
    glGenTextures(1, &road_tex_id);
    glBindTexture(GL_TEXTURE_2D, road_tex_id);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, road_width, road_height, 0, GL_RGBA, GL_UNSIGNED_BYTE, road_data);
    glGenerateMipmap(GL_TEXTURE_2D);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    stbi_image_free(road_data);






    glViewport(0, 0, 800, 800);
    tb[0].reset();
    tb[0].set_center_radius(glm::vec3(0, 0, 0), 1.f); // centro e raggio
    curr_tb = 0;

    proj = glm::perspective(glm::radians(45.f), 1.f, 0.01f, 100.f); //modificato

    glUniformMatrix4fv(basic_shader["uProj"], 1, GL_FALSE, &proj[0][0]);

    r.start(11, 0, 0, 1000); //iniziale 600
    //r.update();
    matrix_stack stack;
    glEnable(GL_DEPTH_TEST);


    // --- SHADOW MAP SETUP ---
    const GLuint SHADOW_WIDTH = 8192, SHADOW_HEIGHT = 8192;
    GLuint depthMapFBO;
    glGenFramebuffers(1, &depthMapFBO);

    // Depth texture
    GLuint depthMap;
    glGenTextures(1, &depthMap);
    glBindTexture(GL_TEXTURE_2D, depthMap);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT,SHADOW_WIDTH, SHADOW_HEIGHT, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    float borderColor[] = { 1.0, 1.0, 1.0, 1.0 };
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor);

    glBindFramebuffer(GL_FRAMEBUFFER, depthMapFBO);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthMap, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    // === SHADOW MAP SPOTLIGHT (faro auto) ===
    const GLuint SPOT_SHADOW_WIDTH = 2048, SPOT_SHADOW_HEIGHT = 2048;
    GLuint depthMapSpotFBO;
    glGenFramebuffers(1, &depthMapSpotFBO);

    GLuint depthMapSpot;
    glGenTextures(1, &depthMapSpot);
    glBindTexture(GL_TEXTURE_2D, depthMapSpot);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, SPOT_SHADOW_WIDTH, SPOT_SHADOW_HEIGHT, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    float borderSpotColor[] = { 1.0, 1.0, 1.0, 1.0 };
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderSpotColor);

    glBindFramebuffer(GL_FRAMEBUFFER, depthMapSpotFBO);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthMapSpot, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    // === SHADOW MAP LAMPIONE ===
    const GLuint LAMP_SHADOW_WIDTH = 2048, LAMP_SHADOW_HEIGHT = 2048;
    GLuint depthMapLampFBO;
    glGenFramebuffers(1, &depthMapLampFBO);

    GLuint depthMapLamp;
    glGenTextures(1, &depthMapLamp);
    glBindTexture(GL_TEXTURE_2D, depthMapLamp);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, LAMP_SHADOW_WIDTH, LAMP_SHADOW_HEIGHT, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    float borderLampColor[] = { 1.0, 1.0, 1.0, 1.0 };
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderLampColor);

    glBindFramebuffer(GL_FRAMEBUFFER, depthMapLampFBO);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthMapLamp, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);


    while (!glfwWindowShouldClose(window)) {
        r.update();
        stack.load_identity();
        stack.push();
        stack.mult(tb[0].scale_matrix());                             // scala dalla trackball
        stack.mult(glm::translate(glm::mat4(1.f), translation));      
        stack.mult(tb[0].matrix());                                   // rotazione della trackball

        float s = 1.f / r.bbox().diagonal();
        glm::vec3 c = r.bbox().center();
        stack.mult(glm::scale(glm::mat4(1.f), glm::vec3(s)));
        stack.mult(glm::translate(glm::mat4(1.f), -c));
        glm::mat4 sceneTransform = stack.m();  // <-- Salva la trasformazione globale

        // === Calcolo della lightSpaceMatrix dal sole ===
        glm::vec4 wLight = glm::normalize(sceneTransform * glm::vec4(r.sunlight_direction(), 0.0f));
        glm::mat4 lightView = glm::lookAt(2.0f * glm::vec3(wLight), glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        glm::mat4 lightProj = glm::ortho(-2.f, 2.f, -2.f, 2.f, 1.0f, 10.f); //proiezione ortografica (sole direzionale)

        glm::mat4 lightSpaceMatrix = lightProj * lightView; //matrice finale che converte coordinate mondo in cordinate della shadow map del sole

        // === Primo pass: genera shadow map SOLE ===
        glViewport(0, 0, SHADOW_WIDTH, SHADOW_HEIGHT);
        glBindFramebuffer(GL_FRAMEBUFFER, depthMapFBO);
        glClear(GL_DEPTH_BUFFER_BIT);

        glUseProgram(shadow_shader.program);
        glUniformMatrix4fv(shadow_shader["uLightSpaceMatrix"], 1, GL_FALSE, &lightSpaceMatrix[0][0]);

        //qua disegno tutti gli oggetti-> ma non calcolo colori, solo profondità
        // --- Lampioni
        for (const auto& lamp : r.lamps()) {
            glm::mat4 model = sceneTransform * glm::translate(glm::mat4(1.f), lamp.pos);
            glUniformMatrix4fv(shadow_shader["uModel"], 1, GL_FALSE, &model[0][0]);
            r_lamppost.bind();
            glDrawElements(GL_TRIANGLES, r_lamppost().count, GL_UNSIGNED_INT, 0);
        }

        // --- Alberi
        for (const auto& tree : r.trees()) {
            glm::mat4 model = sceneTransform * glm::translate(glm::mat4(1.f), tree.pos);
            model = model * glm::scale(glm::mat4(1.f), glm::vec3(0.3f));  // stesso scale del main
            glUniformMatrix4fv(shadow_shader["uModel"], 1, GL_FALSE, &model[0][0]);
            r_tree.bind();
            glDrawElements(GL_TRIANGLES, r_tree().count, GL_UNSIGNED_INT, 0);
        }

        // --- Auto
        for (const auto& car : r.cars()) {
            glm::mat4 model = sceneTransform * car.frame;
            model = model * glm::translate(glm::mat4(1.f), glm::vec3(0, 0.2f, 0));
            model = model * glm::scale(glm::mat4(1.f), glm::vec3(0.1f));
            model = model * glm::rotate(glm::mat4(1.f), glm::radians(180.f), glm::vec3(0, 1, 0));
            glUniformMatrix4fv(shadow_shader["uModel"], 1, GL_FALSE, &model[0][0]);
            r_car.bind();
            glDrawElements(GL_TRIANGLES, r_car().count, GL_UNSIGNED_INT, 0);
        }

        // --- Cameraman
        for (const auto& cam : r.cameramen()) {
            glm::mat4 model = sceneTransform * cam.frame;
            model = model * glm::translate(glm::mat4(1.f), glm::vec3(0, 0.05f, 0));
            model = model * glm::rotate(glm::mat4(1.f), glm::radians(180.f), glm::vec3(0, 1, 0));
            model = model * glm::scale(glm::mat4(1.f), glm::vec3(8.0f));
            glUniformMatrix4fv(shadow_shader["uModel"], 1, GL_FALSE, &model[0][0]);
            r_cameraman.bind();
            glDrawElements(GL_TRIANGLES, r_cameraman().count, GL_UNSIGNED_INT, 0);
        }

        // Terrain nella shadow map
        glm::mat4 terrainModel = sceneTransform;
        glUniformMatrix4fv(shadow_shader["uModel"], 1, GL_FALSE, &terrainModel[0][0]);
        r_terrain.bind();
        glDrawElements(GL_TRIANGLES, r_terrain().count, GL_UNSIGNED_INT, 0);

        // Pista
        glUniformMatrix4fv(shadow_shader["uModel"], 1, GL_FALSE, &sceneTransform[0][0]);
        r_track.bind();
        glDrawElements(GL_TRIANGLES, r_track().count, GL_UNSIGNED_INT, 0);


        glBindFramebuffer(GL_FRAMEBUFFER, 0); // Torna alla finestra

        // === Primo pass: genera shadow map per il LAMPIONE (modalità debug_single_light attiva) ===
        static glm::mat4 lampLightSpaceMatrix; // da passare al secondo pass
        if (debug_single_light && !r.lamps().empty()) {
            glm::vec3 lampWorldPos = glm::vec3(sceneTransform * glm::vec4(r.lamps()[0].pos + glm::vec3(0, 3, 0), 1.0));//posizione da dove parte la luce nel lampione
            glm::vec3 lampTarget = glm::vec3(sceneTransform * glm::vec4(r.lamps()[0].pos, 1.0));//punto verso cui guarda il lampione
            glm::mat4 lampView = glm::lookAt(lampWorldPos, lampTarget, glm::vec3(0, 0, 1));//matrice di vista del lampione
            glm::mat4 lampProj = glm::perspective(glm::radians(150.0f), 1.0f, tb[0].scale_matrix()[0][0] * s * 0.5f, tb[0].scale_matrix()[0][0] * s * 10.0f); //poriezione ampia per simulare cono di luce attorno al lampione
            lampLightSpaceMatrix = lampProj * lampView; //matrice finale

            glViewport(0, 0, LAMP_SHADOW_WIDTH, LAMP_SHADOW_HEIGHT);
            glBindFramebuffer(GL_FRAMEBUFFER, depthMapLampFBO);
            glClear(GL_DEPTH_BUFFER_BIT);

            glUseProgram(shadow_shader.program);
            glUniformMatrix4fv(shadow_shader["uLightSpaceMatrix"], 1, GL_FALSE, &lampLightSpaceMatrix[0][0]);

           

            // --- Alberi
            for (const auto& tree : r.trees()) {
                glm::mat4 model = sceneTransform * glm::translate(glm::mat4(1.f), tree.pos);
                model = model * glm::scale(glm::mat4(1.f), glm::vec3(0.3f));
                glUniformMatrix4fv(shadow_shader["uModel"], 1, GL_FALSE, &model[0][0]);
                r_tree.bind();
                glDrawElements(GL_TRIANGLES, r_tree().count, GL_UNSIGNED_INT, 0);
            }
            // --- Auto
            for (const auto& car : r.cars()) {
                glm::mat4 model = sceneTransform * car.frame;
                model = model * glm::translate(glm::mat4(1.f), glm::vec3(0, 0.2f, 0));
                model = model * glm::scale(glm::mat4(1.f), glm::vec3(0.1f));
                model = model * glm::rotate(glm::mat4(1.f), glm::radians(180.f), glm::vec3(0, 1, 0));
                glUniformMatrix4fv(shadow_shader["uModel"], 1, GL_FALSE, &model[0][0]);
                r_car.bind();
                glDrawElements(GL_TRIANGLES, r_car().count, GL_UNSIGNED_INT, 0);
            }
            // --- Cameramen
            for (const auto& cam : r.cameramen()) {
                glm::mat4 model = sceneTransform * cam.frame;
                model = model * glm::translate(glm::mat4(1.f), glm::vec3(0, 0.05f, 0));
                model = model * glm::rotate(glm::mat4(1.f), glm::radians(180.f), glm::vec3(0, 1, 0));
                model = model * glm::scale(glm::mat4(1.f), glm::vec3(8.0f));
                glUniformMatrix4fv(shadow_shader["uModel"], 1, GL_FALSE, &model[0][0]);
                r_cameraman.bind();
                glDrawElements(GL_TRIANGLES, r_cameraman().count, GL_UNSIGNED_INT, 0);
            }
            // --- Terreno
            glm::mat4 terrainModel = sceneTransform;
            glUniformMatrix4fv(shadow_shader["uModel"], 1, GL_FALSE, &terrainModel[0][0]);
            r_terrain.bind();
            glDrawElements(GL_TRIANGLES, r_terrain().count, GL_UNSIGNED_INT, 0);
            // --- Pista
            glUniformMatrix4fv(shadow_shader["uModel"], 1, GL_FALSE, &sceneTransform[0][0]);
            r_track.bind();
            glDrawElements(GL_TRIANGLES, r_track().count, GL_UNSIGNED_INT, 0);

            glBindFramebuffer(GL_FRAMEBUFFER, 0);
        }

        // === Primo pass: shadow map del FARO ANTERIORE SX della PRIMA AUTO ===
        glm::mat4 carMatrix = sceneTransform * r.cars()[0].frame; //matrice macchina
        glm::vec3 spotPos = glm::vec3(carMatrix * glm::vec4(0.7, 1.0, -1.7, 1.0)); // posizione faro sx
        glm::vec3 spotDir = glm::normalize(glm::vec3(carMatrix * glm::vec4(0, -0.15, -1, 0))); // direzione avanti
        std::cout << "SpotPos: " << spotPos.x << ", " << spotPos.y << ", " << spotPos.z << std::endl;
        std::cout << "SpotDir: " << spotDir.x << ", " << spotDir.y << ", " << spotDir.z << std::endl;
        glm::mat4 spotLightView = glm::lookAt(spotPos, spotPos + spotDir, glm::vec3(0, 1, 0));
        float spotFov = 90.0f; // campo visivo del cono di luce del faro
        float near = tb[0].scale_matrix()[0][0] * s * 1.f;
        float far = tb[0].scale_matrix()[0][0] * s * 1000.f;
        glm::mat4 spotLightProj = glm::perspective(glm::radians(spotFov), 1.0f, near, far);
        glm::mat4 spotLightSpaceMatrix = spotLightProj * spotLightView;


        glViewport(0, 0, SPOT_SHADOW_WIDTH, SPOT_SHADOW_HEIGHT);
        glBindFramebuffer(GL_FRAMEBUFFER, depthMapSpotFBO);
        glClear(GL_DEPTH_BUFFER_BIT);
        glUseProgram(shadow_shader.program);
        glUniformMatrix4fv(shadow_shader["uLightSpaceMatrix"], 1, GL_FALSE, &spotLightSpaceMatrix[0][0]);

        // -- Lampioni
        for (const auto& lamp : r.lamps()) {
            glm::mat4 model = sceneTransform * glm::translate(glm::mat4(1.f), lamp.pos);
            glUniformMatrix4fv(shadow_shader["uModel"], 1, GL_FALSE, &model[0][0]);
            r_lamppost.bind();
            glDrawElements(GL_TRIANGLES, r_lamppost().count, GL_UNSIGNED_INT, 0);
        }
        // -- Cameramen
        for (const auto& cam : r.cameramen()) {
            glm::mat4 model = sceneTransform * cam.frame;
            model = model * glm::translate(glm::mat4(1.f), glm::vec3(0, 0.05f, 0));
            model = model * glm::rotate(glm::mat4(1.f), glm::radians(180.f), glm::vec3(0, 1, 0));
            model = model * glm::scale(glm::mat4(1.f), glm::vec3(8.0f));
            glUniformMatrix4fv(shadow_shader["uModel"], 1, GL_FALSE, &model[0][0]);
            r_cameraman.bind();
            glDrawElements(GL_TRIANGLES, r_cameraman().count, GL_UNSIGNED_INT, 0);
        }
        // -- Alberi
        for (const auto& tree : r.trees()) {
            glm::mat4 model = sceneTransform * glm::translate(glm::mat4(1.f), tree.pos);
            model = model * glm::scale(glm::mat4(1.f), glm::vec3(0.3f));
            glUniformMatrix4fv(shadow_shader["uModel"], 1, GL_FALSE, &model[0][0]);
            r_tree.bind();
            glDrawElements(GL_TRIANGLES, r_tree().count, GL_UNSIGNED_INT, 0);
        }
        // -- Auto
        for (const auto& car : r.cars()) {
            glm::mat4 model = sceneTransform * car.frame;
            model = model * glm::translate(glm::mat4(1.f), glm::vec3(0, 0.2f, 0));
            model = model * glm::scale(glm::mat4(1.f), glm::vec3(0.1f));
            model = model * glm::rotate(glm::mat4(1.f), glm::radians(180.f), glm::vec3(0, 1, 0));
            glUniformMatrix4fv(shadow_shader["uModel"], 1, GL_FALSE, &model[0][0]);
            r_car.bind();
            glDrawElements(GL_TRIANGLES, r_car().count, GL_UNSIGNED_INT, 0);
        }
        // -- Terreno
        terrainModel = sceneTransform;
        glUniformMatrix4fv(shadow_shader["uModel"], 1, GL_FALSE, &terrainModel[0][0]);
        r_terrain.bind();
        glDrawElements(GL_TRIANGLES, r_terrain().count, GL_UNSIGNED_INT, 0);
        // -- Pista
        glUniformMatrix4fv(shadow_shader["uModel"], 1, GL_FALSE, &sceneTransform[0][0]);
        r_track.bind();
        glDrawElements(GL_TRIANGLES, r_track().count, GL_UNSIGNED_INT, 0);

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        

        //render finale (SECONDO PASS)
        glViewport(0, 0, 800, 800); // Ripristina la viewport
        glUseProgram(basic_shader.program);  //  usa qui basic_shader
        glUniformMatrix4fv(basic_shader["uLightSpaceMatrix"], 1, GL_FALSE, &lightSpaceMatrix[0][0]);

        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, depthMap);
        glUniform1i(basic_shader["uShadowMap"], 1);  // ribind della shadow map

        // --- Passa la shadow map del lampione se debug_single_light
        int enableLampSM = (debug_single_light && !r.lamps().empty()) ? 1 : 0;
        glUniform1i(basic_shader["uEnableLampShadowMap"], enableLampSM);

        if (enableLampSM) {
            glUniformMatrix4fv(basic_shader["uLightSpaceMatrixLamp"], 1, GL_FALSE, &lampLightSpaceMatrix[0][0]);
            glActiveTexture(GL_TEXTURE3);
            glBindTexture(GL_TEXTURE_2D, depthMapLamp);
            glUniform1i(basic_shader["uLampShadowMap"], 3);
        }




        // --- Passa la shadow map e la matrice del faro allo shader
        glUniformMatrix4fv(basic_shader["uLightSpaceMatrixSpot"], 1, GL_FALSE, &spotLightSpaceMatrix[0][0]);
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, depthMapSpot);
        glUniform1i(basic_shader["uSpotShadowMap"], 2);


        //seleziono tipo di camera 
        if (selected_camera == 0) {
            view = camera.get_view_matrix();
        }
        else {
            const cameraman& cam = r.cameramen()[selected_camera - 1];

            // Trasforma la posizione e direzione nel mondo normalizzato
            glm::mat4 camMatrix = sceneTransform * cam.frame;

            glm::vec3 eye = glm::vec3(camMatrix * glm::vec4(0.f, 1.5f, 0.f, 1.f));
            glm::vec3 center = glm::vec3(camMatrix * glm::vec4(0.f, 1.5f, -1.f, 1.f));
            glm::vec3 up = glm::vec3(camMatrix * glm::vec4(0.f, 1.f, 0.f, 0.f));

            view = glm::lookAt(eye, center, up);
        }

        glUniformMatrix4fv(basic_shader["uView"], 1, GL_FALSE, &view[0][0]);


        glClearColor(0.3f, 0.3f, 0.3f, 1.f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

        //r.update(); 
        //gestisco input continuo wasd+space
        if (keys[GLFW_KEY_W]) camera.move_forward();
        if (keys[GLFW_KEY_S]) camera.move_backward();
        if (keys[GLFW_KEY_A]) camera.move_left();
        if (keys[GLFW_KEY_D]) camera.move_right();
        if (keys[GLFW_KEY_SPACE]) camera.move_up();        // Salire





        // Usa questa trasformazione per tutto
        glUniformMatrix4fv(basic_shader["uModel"], 1, GL_FALSE, &sceneTransform[0][0]);



        // Assi centrali (RGB) + raggio del sole
        glUseProgram(0);  // Disabilita gli shader per usare glColor e immediate mode
        glMatrixMode(GL_PROJECTION);
        glLoadMatrixf(&proj[0][0]);
        glMatrixMode(GL_MODELVIEW);
        glLoadMatrixf(&(view * stack.m())[0][0]);  // Applica trasformazioni

        glBegin(GL_LINES);
        // Assi centrali (rosso, verde, blu)
        glColor3f(1, 0, 0); glVertex3f(0, 0, 0); glVertex3f(1, 0, 0);
        glColor3f(0, 1, 0); glVertex3f(0, 0, 0); glVertex3f(0, 1, 0);
        glColor3f(0, 0, 1); glVertex3f(0, 0, 0); glVertex3f(0, 0, 1);

        glm::vec3 sun = glm::normalize(r.sunlight_direction());
        std::cout << "Sun direction: " << sun.x << ", " << sun.y << ", " << sun.z << std::endl;


        glColor3f(0, 0, 1);
        glVertex3f(0, 0, 0);
        glVertex3f(sun.x, sun.y, sun.z);
        glEnd();

        glUseProgram(basic_shader.program);

        glUniformMatrix4fv(basic_shader["uLightSpaceMatrix"], 1, GL_FALSE, &lightSpaceMatrix[0][0]);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, depthMap);
        glUniform1i(basic_shader["uShadowMap"], 1);  // Texture unit 1
        glm::vec3 light_from_sun = sun; // da dove arriva la luce
        glUniform3f(basic_shader["uLDir"], light_from_sun.x, light_from_sun.y, light_from_sun.z);
        glUniform3f(basic_shader["uSunColor"], 1.0f, 1.0f, 1.0f);







        // -- Passa tutte le posizioni dei lampioni come uniform array (MODALITÀ DEBUG K)
        std::vector<glm::vec3> lampPositions;
        if (debug_single_light && !r.lamps().empty()) //modalità uno o tutti lampioni
            lampPositions.push_back(r.lamps()[0].pos); // Solo il primo lampione
        else
            for (const auto& obj : r.lamps())
                lampPositions.push_back(obj.pos);


        // Assumiamo massimo 32 lampioni
        int numLamps = std::min((int)lampPositions.size(), 32);
        glUniform1i(basic_shader["uNumLamps"], numLamps); // qua invio il numero effettivo di lampioni usati

        float base_radius = 0.03f;  // raggio nella scena norm
        float scaled_radius = tb[0].scale_matrix()[0][0] * s * 9.f; 

        glUniform1f(basic_shader["uLampRadius"], scaled_radius);
        std::cout << "uLampRadius: " << scaled_radius << std::endl;


        glm::vec3 transformedLamps[32]; // riempito sotto con scenetraform +offset verticale


        // === Posizioni e direzioni fari auto ===
        std::vector<glm::vec3> spotsCoords;
        std::vector<glm::vec3> spotsDir;

        if (debug_single_light && !r.cars().empty()) {
            // Solo fari della PRIMA AUTO
            glm::mat4 carMatrix = sceneTransform * r.cars()[0].frame; //matrice mondo della prima auto (scena *frame auto)
            glm::vec3 left = glm::vec3(carMatrix * glm::vec4(0.3, 0.5, -0.3, 1.0));
            glm::vec3 right = glm::vec3(carMatrix * glm::vec4(-0.3, 0.5, -0.3, 1.0));
            glm::vec3 dir = -glm::normalize(glm::vec3(carMatrix * glm::vec4(0, 0, -1, 0)));
            spotsCoords.push_back(left);
            spotsCoords.push_back(right);
            spotsDir.push_back(dir);
        }
        else {
            for (const auto& car : r.cars()) {   // modalità con tutte le auto 
                glm::mat4 carMatrix = sceneTransform * car.frame;
                glm::vec3 left = glm::vec3(carMatrix * glm::vec4(0.3, 0.5, -0.3, 1.0));
                glm::vec3 right = glm::vec3(carMatrix * glm::vec4(-0.3, 0.5, -0.3, 1.0));
                glm::vec3 dir = -glm::normalize(glm::vec3(carMatrix * glm::vec4(0, 0, -1, 0)));
                spotsCoords.push_back(left);
                spotsCoords.push_back(right);
                spotsDir.push_back(dir);
            }
        }



        // --- Passa uniform allo shader ---
        int numSpots = spotsCoords.size();

        // RICORDA nel frag unumcarspots viene usato come numero di auto poi nello shader accedo con ucarspotposition 

        glUniform1i(basic_shader["uNumCarSpots"], debug_single_light ? 1 : r.cars().size()); // 1 o tutte le auto



        glUniform3fv(basic_shader["uCarSpotPositions"], spotsCoords.size(), glm::value_ptr(spotsCoords[0]));//posizioni e puntatore primo elemento
        glUniform3fv(basic_shader["uCarSpotDirections"], spotsDir.size(), glm::value_ptr(spotsDir[0])); // direzione e puntatore primo elemento



        glUniform1f(basic_shader["uCarSpotCutoff"], cos(glm::radians(45.0f))); //angolo cono
        float carSpotRadius = tb[0].scale_matrix()[0][0] * s * 15.f; // lunghezza faro
        glUniform1f(basic_shader["uCarSpotRadius"], carSpotRadius);


        //trasforma le posizioni lampioni in spazio mondo normalizzato e aggiunge offset per altezza
        glm::vec3 offset(0.f, 3.f, 0.f); //alzo il punto luce di 3
        for (int i = 0; i < numLamps; ++i) {
            glm::vec4 lampWorld = sceneTransform * glm::vec4(lampPositions[i] + offset, 1.0f); //applico trasformazione globale della scena
            transformedLamps[i] = glm::vec3(lampWorld);
        }

        GLint loc = glGetUniformLocation(basic_shader.program, "uLampPositions"); 
        glUniform3fv(loc, numLamps, glm::value_ptr(transformedLamps[0]));




        glUniformMatrix4fv(basic_shader["uModel"], 1, GL_FALSE, &sceneTransform[0][0]);


        // Terreno
        glUniform3f(basic_shader["uColor"], -1.f, 0.f, 0.f);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, tex_id);
        glUniform1i(basic_shader["uTex"], 0);
        r_terrain.bind();
        glDrawElements(GL_TRIANGLES, r_terrain().count, GL_UNSIGNED_INT, 0);

        // Pista
        glUniform1i(basic_shader["uShading"], 1); // FLAT shading per la pista
        stack.push();
        stack.mult(glm::translate(glm::mat4(1.f), glm::vec3(0.f, 0.24f, 0.f))); // elevazione di 0.22 per la pista
        glUniformMatrix4fv(basic_shader["uModel"], 1, GL_FALSE, &stack.m()[0][0]);

        glUniform3f(basic_shader["uColor"], -1.f, 0.f, 0.f);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, road_tex_id);
        glUniform1i(basic_shader["uTex"], 0);

        r_track.bind();
        glDrawArrays(GL_TRIANGLE_STRIP, 0, r_track.vn);

        stack.pop();

        glUniform1i(basic_shader["uShading"], 1); // SMOOTH shading per gli altri oggetti


        // Lampioni (solo modello e texture, senza luce)
        for (const auto& lamp : r.lamps()) {
            stack.push();
            stack.mult(glm::translate(glm::mat4(1.f), lamp.pos + glm::vec3(0, 0, 0)));

            stack.mult(glm::scale(glm::mat4(1.f), glm::vec3(1.f)));
            glUniformMatrix4fv(basic_shader["uModel"], 1, GL_FALSE, &stack.m()[0][0]);



            glUniform3f(basic_shader["uColor"], -1.0f, 0.0f, 0.0f);
            // usa solo colore bianco per test

            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, lamp_tex_id);


            glUniform1i(basic_shader["uTex"], 0);

            r_lamppost.bind();
            glDrawElements(GL_TRIANGLES, r_lamppost().count, GL_UNSIGNED_INT, 0);
            stack.pop();
        }



        // Frame centrale
        glUniform3f(basic_shader["uColor"], -1.f, 0.6f, 0.f);
        fram.bind();
        glDrawArrays(GL_LINES, 0, 6);



        // Auto (modellini 3D)
        for (unsigned int ic = 0; ic < r.cars().size(); ++ic) {
            stack.push();

            stack.mult(r.cars()[ic].frame);
            stack.mult(glm::translate(glm::mat4(1.f), glm::vec3(0, 0.2f, 0.0f)));  // altezza macchina dal terreno
            stack.mult(glm::scale(glm::mat4(1.f), glm::vec3(0.1f))); // scala auto 
            stack.mult(glm::rotate(glm::mat4(1.f), glm::radians(180.0f), glm::vec3(0, 1, 0))); // rotazione altrimenti le macchine vanno al contrario

            glUniformMatrix4fv(basic_shader["uModel"], 1, GL_FALSE, &stack.m()[0][0]);

            glUniform3f(basic_shader["uColor"], -1.f, 0.f, 0.f); // forza uso texture
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, car_tex_id); // bind texture dell'auto
            glUniform1i(basic_shader["uTex"], 0);


            r_car.bind();
            glDrawElements(GL_TRIANGLES, r_car().count, GL_UNSIGNED_INT, 0);
            stack.pop();
        }



        // Cameramen (con rotazione e scala corretta)
        for (unsigned int ic = 0; ic < r.cameramen().size(); ++ic) {
            stack.push();
            stack.mult(r.cameramen()[ic].frame);
            stack.mult(glm::translate(glm::mat4(1.f), glm::vec3(0, 0.05f, 0.0f))); // alzata cameramen per evitare compenetrazione
            stack.mult(glm::rotate(glm::mat4(1.f), glm::radians(180.f), glm::vec3(0, 1, 0))); // rotazione Y di 180°
            stack.mult(glm::scale(glm::mat4(1.f), glm::vec3(8.0f))); // scala aumentata
            glUniformMatrix4fv(basic_shader["uModel"], 1, GL_FALSE, &stack.m()[0][0]);

            glUniform3f(basic_shader["uColor"], -1.f, 0.f, 0.f); // uso texture
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, cameraman_tex_id);
            glUniform1i(basic_shader["uTex"], 0);

            r_cameraman.bind();
            glDrawElements(GL_TRIANGLES, r_cameraman().count, GL_UNSIGNED_INT, 0);
            stack.pop();
        }






        // Alberi con texture (fattree.obj + fat tree.png)
        for (const auto& tree : r.trees()) {
            stack.push();
            stack.mult(glm::translate(glm::mat4(1.f), tree.pos));
            stack.mult(glm::scale(glm::mat4(1.f), glm::vec3(0.3f))); // Regola se necessario
            glUniformMatrix4fv(basic_shader["uModel"], 1, GL_FALSE, &stack.m()[0][0]);

            glUniform3f(basic_shader["uColor"], -1.f, 0.f, 0.f); // usa texture
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, tree_tex_id);
            glUniform1i(basic_shader["uTex"], 0);

            r_tree.bind();
            glDrawElements(GL_TRIANGLES, r_tree().count, GL_UNSIGNED_INT, 0);
            stack.pop();
        }







        stack.pop();

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glUseProgram(0);
    glfwTerminate();
    return 0;
}
