#include <U8g2lib.h>
#include <Wire.h>
#include "DHTesp.h"

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <mbedtls/md.h>

#include <Chirale_TensorFlowLite.h>
#include "tensorflow/lite/c/common.h"
#include "tensorflow/lite/micro/micro_interpreter.h"
#include "tensorflow/lite/micro/all_ops_resolver.h"

#include "model.h"

const char* ssid = "sua rede";
const char* password = "sua senha";


// TUYA
const char* TUYA_CLIENT_ID     = "adicione aqui";
const char* TUYA_CLIENT_SECRET = "adicione aqui";
const char* TUYA_BASE_URL      = "https://openapi.tuyaus.com";
const char* DEVICE             = "adicione aqui";

const char* CODE_POWER = "power";

String tuyaAccessToken = "";
int64_t tuyaTokenExpiry = 0;
int64_t tuyaTimeOffset  = 0;

// IA / SENSOR
const int NUM_AMOSTRAS = 100;
float historico[NUM_AMOSTRAS];
int indiceHistorico = 0;
bool bufferCheio = false;

const int pinoDados = 27;
DHTesp dht;

U8G2_SSD1306_128X64_NONAME_F_SW_I2C u8g2(U8G2_R0, 15, 4, 16);

constexpr int tensorArenaSize = 16 * 1024;
uint8_t tensorArena[tensorArenaSize];

const tflite::Model* model_tflite = nullptr;
tflite::MicroInterpreter* interpreter = nullptr;
TfLiteTensor* input = nullptr;
TfLiteTensor* output = nullptr;

const float media[]  = { adicione os valore };
const float desvio[] = { adicione os valores };

float tempAnterior = 0.0;
bool primeiraLeitura = true;
bool tvLigada = false;

String hmacSHA256(const String& key, const String& data) {
  byte hmacResult[32];
  mbedtls_md_context_t ctx;
  mbedtls_md_init(&ctx);
  mbedtls_md_setup(&ctx, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 1);
  mbedtls_md_hmac_starts(&ctx, (const unsigned char*)key.c_str(), key.length());
  mbedtls_md_hmac_update(&ctx, (const unsigned char*)data.c_str(), data.length());
  mbedtls_md_hmac_finish(&ctx, hmacResult);
  mbedtls_md_free(&ctx);

  String result = "";
  for (int i = 0; i < 32; i++) {
    if (hmacResult[i] < 0x10) result += "0";
    result += String(hmacResult[i], HEX);
  }
  result.toUpperCase();
  return result;
}

String sha256Hex(const String& inputText) {
  byte hash[32];
  mbedtls_sha256_context ctx;
  mbedtls_sha256_init(&ctx);
  mbedtls_sha256_starts(&ctx, 0);
  mbedtls_sha256_update(&ctx, (const unsigned char*)inputText.c_str(), inputText.length());
  mbedtls_sha256_finish(&ctx, hash);
  mbedtls_sha256_free(&ctx);

  String out;
  for (int i = 0; i < 32; i++) {
    char buf[3];
    sprintf(buf, "%02x", hash[i]);
    out += buf;
  }
  return out;
}

int64_t tuyaAgora() {
  return (int64_t)millis() + tuyaTimeOffset;
}

String tsString(int64_t ts) {
  char buf[25];
  sprintf(buf, "%lld", (long long)ts);
  return String(buf);
}

bool sincronizarTempoTuya() {
  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;
  http.setTimeout(10000);
  http.begin(client, String(TUYA_BASE_URL) + "/v1.0/token?grant_type=1");
  http.addHeader("client_id", TUYA_CLIENT_ID);
  http.addHeader("sign", "0");
  http.addHeader("t", "0");
  http.addHeader("sign_method", "HMAC-SHA256");

  int httpCode = http.GET();
  String payload = http.getString();
  http.end();

  if (httpCode <= 0) return false;

  StaticJsonDocument<256> doc;
  if (deserializeJson(doc, payload)) return false;

  int64_t tServidor = doc["t"].as<long long>();
  if (tServidor < 1000000000000LL) return false;

  tuyaTimeOffset = tServidor - (int64_t)millis();
  return true;
}

bool obterTokenTuya() {
  int64_t ts = tuyaAgora();
  String nonce = "1234567890abcdef";
  String contentSHA256 = "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855";

  String stringToSign = "GET\n" + contentSHA256 + "\n\n/v1.0/token?grant_type=1";
  String str = String(TUYA_CLIENT_ID) + tsString(ts) + nonce + stringToSign;
  String sign = hmacSHA256(TUYA_CLIENT_SECRET, str);

  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;
  http.begin(client, String(TUYA_BASE_URL) + "/v1.0/token?grant_type=1");
  http.addHeader("client_id", TUYA_CLIENT_ID);
  http.addHeader("sign", sign);
  http.addHeader("t", tsString(ts));
  http.addHeader("nonce", nonce);
  http.addHeader("sign_method", "HMAC-SHA256");

  int code = http.GET();
  String payload = http.getString();
  http.end();

  if (code != 200) return false;

  StaticJsonDocument<1024> doc;
  if (deserializeJson(doc, payload)) return false;
  if (!doc["success"].as<bool>()) return false;

  tuyaAccessToken = doc["result"]["access_token"].as<String>();
  int expireIn = doc["result"]["expire_time"].as<int>();
  tuyaTokenExpiry = millis() + ((long long)expireIn - 60) * 1000LL;

  Serial.println("[Tuya] Token gerado");
  return true;
}

bool garantirTokenTuya() {
  if (tuyaAccessToken == "" || (long)millis() >= tuyaTokenExpiry) {
    return obterTokenTuya();
  }

  return true;
}

bool enviarComandoTuya(String deviceId, String code, String value) {
  if (!garantirTokenTuya()) {
    Serial.println("[Tuya] Falha ao obter token");
    return false;
  }

  String path = "/v1.0/devices/" + deviceId + "/commands";
  String body =
    "{\"commands\":[{\"code\":\"" + code +
    "\",\"value\":" + value + "}]}";
  String bodyHash = sha256Hex(body);

  String stringToSign = "POST\n" + bodyHash + "\n\n" + path;

  int64_t ts = tuyaAgora();
  String nonce = "1234567890abcdef";

  String str = String(TUYA_CLIENT_ID) + tuyaAccessToken + tsString(ts) + nonce + stringToSign;
  String sign = hmacSHA256(TUYA_CLIENT_SECRET, str);

  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;
  http.begin(client, String(TUYA_BASE_URL) + path);
  http.addHeader("client_id", TUYA_CLIENT_ID);
  http.addHeader("access_token", tuyaAccessToken);
  http.addHeader("t", tsString(ts));
  http.addHeader("nonce", nonce);
  http.addHeader("sign", sign);
  http.addHeader("sign_method", "HMAC-SHA256");
  http.addHeader("Content-Type", "application/json");

  Serial.println("[Tuya] BODY:");
  Serial.println(body);
  int httpCode = http.POST(body);
  String resposta = http.getString();
  http.end();

  Serial.println("[Tuya] HTTP: " + String(httpCode));
  Serial.println("[Tuya] " + resposta);

  StaticJsonDocument<256> doc;
  if (!deserializeJson(doc, resposta)) {
    return doc["success"].as<bool>();
  }

  return false;
}

bool enviarPowerTV() {

  if (tvLigada) {
    return enviarComandoTuya(
      DEVICE,
      "PowerOn",
      "\"PowerOn\""
    );
  } else {
    return enviarComandoTuya(
      DEVICE,
      "PowerOff",
      "\"PowerOff\""
    );
  }

}

//consulta o status atual do dispositivo na Tuya e retorna o estado ligado/desligado
bool consultarEstadoTuya(String deviceId, String code, bool &estadoAtual) {
  if (!garantirTokenTuya()) {
    Serial.println("[Tuya] Falha ao obter token para consulta de status");
    return false;
  }

  String path = "/v1.0/devices/" + deviceId + "/status";
  String bodyHash = sha256Hex("");

  String stringToSign = "GET\n" + bodyHash + "\n\n" + path;

  int64_t ts = tuyaAgora();
  String nonce = "1234567890abcdef";

  String str = String(TUYA_CLIENT_ID) + tuyaAccessToken + tsString(ts) + nonce + stringToSign;
  String sign = hmacSHA256(TUYA_CLIENT_SECRET, str);

  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;
  http.begin(client, String(TUYA_BASE_URL) + path);
  http.addHeader("client_id", TUYA_CLIENT_ID);
  http.addHeader("access_token", tuyaAccessToken);
  http.addHeader("t", tsString(ts));
  http.addHeader("nonce", nonce);
  http.addHeader("sign", sign);
  http.addHeader("sign_method", "HMAC-SHA256");
  http.addHeader("Content-Type", "application/json");

  int httpCode = http.GET();
  String resposta = http.getString();
  http.end();

  Serial.println("[Tuya] Status HTTP: " + String(httpCode));
  Serial.println("[Tuya] " + resposta);

  if (httpCode != 200) return false;

  StaticJsonDocument<512> doc;
  if (deserializeJson(doc, resposta)) return false;
  if (!doc["success"].as<bool>()) return false;

  JsonArray result = doc["result"].as<JsonArray>();
  for (JsonObject item : result) {
    String itemCode = item["code"].as<String>();
    if (itemCode == code) {
      if (item["value"].is<bool>()) {
        estadoAtual = item["value"].as<bool>();
      } else {
        String v = item["value"].as<String>();
        estadoAtual = (v == "1" || v == "true" || v == "True");
      }
      return true;
    }
  }

  Serial.println("[Tuya] Code '" + code + "' nao encontrado no status");
  return false;
}

float limitar(float valor, float minimo, float maximo) {
  if (valor < minimo) return minimo;
  if (valor > maximo) return maximo;
  return valor;
}

float calcularConforto() {
  int total = bufferCheio ? NUM_AMOSTRAS : indiceHistorico;

  if (total < 5) {
    return 24.0;
  }

  float soma = 0.0;
  for (int i = 0; i < total; i++) {
    soma += historico[i];
  }

  float mediaHistorico = soma / total;
  return limitar(mediaHistorico, 23.0, 26.0);
}

void conectarWiFi() {
  Serial.print("[WiFi] Conectando");
  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\n[WiFi] OK");
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("=== BOOT IA + TUYA ===");

  u8g2.begin();
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_6x12_tr);
  u8g2.drawStr(0, 20, "Iniciando...");
  u8g2.sendBuffer();

  conectarWiFi();

  while (!sincronizarTempoTuya()) {
    Serial.println("[Tuya] Falha ao alinhar horario, tentando de novo...");
    delay(1000);
  }

  obterTokenTuya();

  //lê o estado real do ar-condicionado logo no boot, para não começar com a variável tvLigada de forma dessincronizada
  bool estadoInicial;
  if (consultarEstadoTuya(DEVICE, CODE_POWER, estadoInicial)) {
    tvLigada = estadoInicial;
    Serial.println(String("[Sync] Estado inicial do AC: ") + (tvLigada ? "LIGADO" : "DESLIGADO"));
  } else {
    Serial.println("[Sync] Nao foi possivel ler estado inicial, assumindo DESLIGADO");
  }

  dht.setup(pinoDados, DHTesp::DHT22);

  model_tflite = tflite::GetModel(model);

  static tflite::AllOpsResolver resolver;
  static tflite::MicroInterpreter static_interpreter(
    model_tflite, resolver, tensorArena, tensorArenaSize
  );

  interpreter = &static_interpreter;

  if (interpreter->AllocateTensors() != kTfLiteOk) {
    Serial.println("[ERRO] AllocateTensors falhou!");
    while (true) delay(1000);
  }

  input = interpreter->input(0);
  output = interpreter->output(0);

  Serial.println("[Sistema] Pronto");

  u8g2.clearBuffer();
  u8g2.drawStr(0, 20, "Sistema OK");
  u8g2.sendBuffer();
}

void loop() {
  delay(5000);

  float temp = dht.getTemperature();
  float hum = dht.getHumidity();

  if (isnan(temp) || isnan(hum)) {
    Serial.println("[ERRO] Falha ao ler DHT22");

    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_6x12_tr);
    u8g2.drawStr(0, 20, "Erro no DHT22");
    u8g2.sendBuffer();

    return;
  }

  if (primeiraLeitura) {
    tempAnterior = temp;
    primeiraLeitura = false;
  }

  historico[indiceHistorico++] = temp;

  if (indiceHistorico >= NUM_AMOSTRAS) {
    indiceHistorico = 0;
    bufferCheio = true;
  }

  unsigned long ms = millis();
  int hora = (ms / 3600000) % 24;
  int minuto = (ms / 60000) % 60;
  float horaNumerica = hora + (minuto / 60.0);

  float delta = temp - tempAnterior;
  tempAnterior = temp;

  float rawData[5] = {
    1.0,
    horaNumerica,
    temp,
    hum,
    delta
  };

  for (int i = 0; i < 5; i++) {
    input->data.f[i] = (rawData[i] - media[i]) / desvio[i];
  }

  if (interpreter->Invoke() != kTfLiteOk) {
    Serial.println("[ERRO] Invoke falhou!");
    return;
  }

  float tempPrevista = output->data.f[0];
  float tendencia = tempPrevista - temp;
  float conforto = calcularConforto();
  float margem = 0.8;

  bool estadoReal;
  if (consultarEstadoTuya(DEVICE, CODE_POWER, estadoReal)) {
    if (estadoReal != tvLigada) {
      Serial.println(String("[Sync] Estado divergente! App/local=") + (estadoReal ? "LIGADO" : "DESLIGADO") +
                      " | Interno=" + (tvLigada ? "LIGADO" : "DESLIGADO") + " -> corrigindo.");
      tvLigada = estadoReal;
    }
  } else {
    Serial.println("[AVISO] Nao foi possivel confirmar estado real do AC. Usando ultimo estado conhecido.");
  }

  String decisao = "MANTER";
  bool deveEnviarPower = false;

  if (!tvLigada && tempPrevista > conforto + margem) {
    decisao = "LIGAR";
    tvLigada = true;
    deveEnviarPower = true;
  } else if (tvLigada && tempPrevista < conforto - margem) {
    decisao = "DESLIGAR";
    tvLigada = false;
    deveEnviarPower = true;
  }

  if (deveEnviarPower) {
    bool ok = enviarPowerTV();

    if (!ok) {
      tvLigada = !tvLigada;
      decisao = "ERRO TUYA";
    }
  }

  Serial.println("==========");
  Serial.printf("Temp:     %.1f C\n", temp);
  Serial.printf("Umidade:  %.1f %%\n", hum);
  Serial.printf("Prevista: %.1f C\n", tempPrevista);
  Serial.printf("Conforto: %.1f C\n", conforto);
  Serial.printf("Tendencia:%.2f\n", tendencia);
  Serial.printf("AC:       %s\n", tvLigada ? "LIGADA" : "DESLIGADA");
  Serial.printf("Decisao:  %s\n", decisao.c_str());

  char linhaTemp[20];
  char linhaPrev[20];
  char linhaConf[24];
  char linhaTend[20];
  char linhaTV[24];

  snprintf(linhaTemp, sizeof(linhaTemp), "Temp: %.1f C", temp);
  snprintf(linhaPrev, sizeof(linhaPrev), "Prev: %.1f C", tempPrevista);
  snprintf(linhaConf, sizeof(linhaConf), "Conf: %.1f C", conforto);
  snprintf(linhaTend, sizeof(linhaTend), "Tend: %.2f", tendencia);
  snprintf(linhaTV, sizeof(linhaTV), "AC:%s %s", tvLigada ? "ON" : "OFF", decisao.c_str());

  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_6x12_tr);

  u8g2.drawStr(0, 10, linhaTemp);
  u8g2.drawStr(0, 22, linhaPrev);
  u8g2.drawStr(0, 34, linhaConf);
  u8g2.drawStr(0, 46, linhaTend);
  u8g2.drawStr(0, 58, linhaTV);

  u8g2.sendBuffer();
}