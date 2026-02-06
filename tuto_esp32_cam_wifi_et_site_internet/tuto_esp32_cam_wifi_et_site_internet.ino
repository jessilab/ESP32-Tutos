#include "esp_camera.h"
#include <WiFi.h>
#include "esp_http_server.h"

// Ecris le nom du wifi que tu utilises et le mot de passe correspondant
const char* wifiName = "TON_WIFI";
const char* wifiPass = "TON_MDP_WIFI";

#define PWDN 32
#define RESET -1
#define XCLK 0
#define SDA 26
#define SCL 27
#define D7 35
#define D6 34
#define D5 39
#define D4 36
#define D3 21
#define D2 19
#define D1 18
#define D0 5
#define VSYNC 25
#define HREF 23
#define PCLK 22

httpd_handle_t mainServer = NULL;
httpd_handle_t streamServer = NULL;

static const uint32_t STREAM_FRAME_DELAY_MS = 180;

static const char page[] PROGMEM = R"rawliteral(
<!doctype html>
<html>
<head>
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>ESP32 CAM</title>
<style>
body{margin:0;background:#ffe3f0;font-family:system-ui}
.box{max-width:800px;margin:18px auto;background:white;padding:18px;border-radius:20px}
button{padding:12px 18px;font-size:16px;border-radius:14px;border:none;cursor:pointer}
.photo{background:#ff4da6;color:white;font-weight:700}
.reset{border:2px solid #ff4da6;background:white}
img{width:100%;border-radius:20px;margin-top:18px;background:#f4f4f4;border:0px solid black;transition:0.2s}
img.photoTaken{border:10px solid black;}
img.live{border:0px solid black;}
</style>
</head>
<body>
<div class="box">
<h2>ESP32 CAM</h2>
<button class="photo" onclick="photo()">Prendre une photo</button>
<button class="reset" onclick="live()">Live</button>
<img id="img" class="live">
</div>
<script>
const host = location.hostname;
const streamUrl = `http://${host}:81/stream`;
const capUrl = `http://${host}/capture`;
const img = document.getElementById('img');

function photo(){
  img.src = capUrl + "?" + Date.now();
  img.classList.remove("live");
  img.classList.add("photoTaken");
}

function live(){
  img.src = streamUrl + "?" + Date.now();
  img.classList.remove("photoTaken");
  img.classList.add("live");
}

live();
</script>
</body>
</html>
)rawliteral";

static esp_err_t pageShow(httpd_req_t *req){
  httpd_resp_set_type(req, "text/html");
  return httpd_resp_send(req, page, HTTPD_RESP_USE_STRLEN);
}

static esp_err_t takePhoto(httpd_req_t *req){
  camera_fb_t *pic = esp_camera_fb_get();
  if(!pic){return ESP_FAIL;}
  httpd_resp_set_type(req,"image/jpeg");
  esp_err_t res = httpd_resp_send(req,(const char*)pic->buf,pic->len);
  esp_camera_fb_return(pic);
  return res;
}

static esp_err_t liveStream(httpd_req_t *req){
  static const char* _STREAM_CONTENT_TYPE = "multipart/x-mixed-replace;boundary=frame";
  static const char* _BOUNDARY = "\r\n--frame\r\n";
  static const char* _JPG_HDR_FMT = "Content-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n";

  httpd_resp_set_type(req, _STREAM_CONTENT_TYPE);

  while(true){
    camera_fb_t *pic = esp_camera_fb_get();
    if(!pic) return ESP_FAIL;

    if(httpd_resp_send_chunk(req,_BOUNDARY,strlen(_BOUNDARY)) != ESP_OK){
      esp_camera_fb_return(pic);
      break;
    }

    char head[80];
    int hlen = snprintf(head,sizeof(head),_JPG_HDR_FMT,(unsigned int)pic->len);

    if(httpd_resp_send_chunk(req,head,hlen) != ESP_OK){
      esp_camera_fb_return(pic);
      break;
    }

    if(httpd_resp_send_chunk(req,(const char*)pic->buf,pic->len) != ESP_OK){
      esp_camera_fb_return(pic);
      break;
    }

    esp_camera_fb_return(pic);
    vTaskDelay(pdMS_TO_TICKS(STREAM_FRAME_DELAY_MS));
  }

  httpd_resp_send_chunk(req,NULL,0);
  return ESP_OK;
}

static void startWeb(){
  httpd_config_t config1 = HTTPD_DEFAULT_CONFIG();
  config1.server_port = 80;
  config1.ctrl_port = 32000;

  httpd_uri_t home = {"/",HTTP_GET,pageShow,NULL};
  httpd_uri_t photo = {"/capture",HTTP_GET,takePhoto,NULL};

  httpd_start(&mainServer,&config1);
  httpd_register_uri_handler(mainServer,&home);
  httpd_register_uri_handler(mainServer,&photo);

  httpd_config_t config2 = HTTPD_DEFAULT_CONFIG();
  config2.server_port = 81;
  config2.ctrl_port = 32001;

  httpd_uri_t stream = {"/stream",HTTP_GET,liveStream,NULL};

  httpd_start(&streamServer,&config2);
  httpd_register_uri_handler(streamServer,&stream);
}

void setup(){
  Serial.begin(115200);

  camera_config_t cam;
  cam.ledc_channel = LEDC_CHANNEL_0;
  cam.ledc_timer = LEDC_TIMER_0;
  cam.pin_d0 = D0;
  cam.pin_d1 = D1;
  cam.pin_d2 = D2;
  cam.pin_d3 = D3;
  cam.pin_d4 = D4;
  cam.pin_d5 = D5;
  cam.pin_d6 = D6;
  cam.pin_d7 = D7;
  cam.pin_xclk = XCLK;
  cam.pin_pclk = PCLK;
  cam.pin_vsync = VSYNC;
  cam.pin_href = HREF;
  cam.pin_sccb_sda = SDA;
  cam.pin_sccb_scl = SCL;
  cam.pin_pwdn = PWDN;
  cam.pin_reset = RESET;
  cam.xclk_freq_hz = 20000000;
  cam.pixel_format = PIXFORMAT_JPEG;
  cam.frame_size = FRAMESIZE_QVGA;
  cam.jpeg_quality = 14;
  cam.fb_count = 2;

  esp_camera_init(&cam);

  sensor_t *s = esp_camera_sensor_get();
  s->set_hmirror(s,1);
  s->set_vflip(s,1);

  WiFi.begin(wifiName,wifiPass);
  while(WiFi.status()!=WL_CONNECTED){delay(300);}

  Serial.println(WiFi.localIP());
  startWeb();
}

void loop(){}
