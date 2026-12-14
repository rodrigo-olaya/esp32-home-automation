#include "camera.h"

static const char *CAM_TAG = "camera";

cam_status_t cam_status = CAM_ON;   // start sending after a power cut; the dashboard's CAM_OFF turns it off

esp_err_t camera_init(){
    //initialize the camera
    esp_err_t err = esp_camera_init(&camera_config);
    if (err != ESP_OK) {
        ESP_LOGE(CAM_TAG, "Camera Init Failed");
        return err;
    }

    // Tune the OV2640 for a security view: neutral picture, auto exposure and white balance,
    // and enough gain to see in a dim room.
    sensor_t *s = esp_camera_sensor_get();
    if (s != NULL) {
        s->set_whitebal(s, 1);       // auto white balance
        s->set_awb_gain(s, 1);
        s->set_wb_mode(s, 0);
        s->set_exposure_ctrl(s, 1);  // auto exposure
        s->set_aec2(s, 1);           // AEC DSP: better exposure when the light changes
        s->set_ae_level(s, 0);
        s->set_gain_ctrl(s, 1);      // auto gain
        s->set_gainceiling(s, GAINCEILING_8X); // brighter in dim rooms, a little noisier
        s->set_brightness(s, 0);
        s->set_contrast(s, 0);
        s->set_saturation(s, 0);
        s->set_sharpness(s, 0);
        s->set_denoise(s, 1);
        s->set_lenc(s, 1);           // lens correction (less dark corners)
        s->set_hmirror(s, 0);
        s->set_vflip(s, 0);
        ESP_LOGI(CAM_TAG, "Sensor tuning applied");
    } else {
        ESP_LOGW(CAM_TAG, "Could not get sensor handle for tuning");
    }

    return ESP_OK;
}

esp_err_t camera_capture(){
    camera_fb_t * fb = esp_camera_fb_get();
    if (!fb) {
        ESP_LOGE(CAM_TAG, "Camera Capture Failed");
        return ESP_FAIL;
    }


    publish_data(fb);
  
    //return the frame buffer back to the driver for reuse
    esp_camera_fb_return(fb);
    return ESP_OK;
}

void turn_camera_on_or_off(esp_mqtt_event_handle_t event) {
    char data[event->data_len + 1];
    memcpy(data, event->data, event->data_len);
    data[event->data_len] = '\0';

    if (strcmp(data, "CAM_OFF") == 0 && cam_status == CAM_ON) {
        ESP_LOGI(CAM_TAG, "Received Camera OFF command");
        cam_status = CAM_OFF;
    }
    else if (strcmp(data, "CAM_ON") == 0 && cam_status == CAM_OFF) {
        ESP_LOGI(CAM_TAG, "Received Camera ON command");
        cam_status = CAM_ON;
    }
}

#define CAPTURE_PERIOD_MS 200   // at most 5 frames per second; a slow publish just stretches the period

void camera_handler(){
    TickType_t lastWake = xTaskGetTickCount();
    while (1){
        if (cam_status == CAM_ON) {
            camera_capture();
        }
        vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(CAPTURE_PERIOD_MS));
    }
}
