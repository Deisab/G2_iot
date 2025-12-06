/* Includes ---------------------------------------------------------------- */
#include <Deisab-project-1_inferencing.h> // Sua biblioteca do Edge Impulse
#include <WiFi.h>
#include <PubSubClient.h>
// #include <Adafruit_MLX90614.h> // Descomente se for usar o MLX ou a lib do seu sensor

/* Configurações WiFi e MQTT ----------------------------------------------- */
const char* ssid = "AMF-CORP";
const char* password = "@MF$4515";
const char* mqtt_server = "broker.hivemq.com"; // Seu broker

// *** ALTERAÇÃO AQUI ***
// Atualizado para o tópico que você mostrou na imagem
const char* topico_publicacao = "G2gabrieltelles"; 

WiFiClient espClient;
PubSubClient client(espClient);

/* Variáveis Globais ------------------------------------------------------- */
// O buffer que vai guardar os dados reais do sensor
float features[EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE]; 

// Instância do sensor (Exemplo)
// Adafruit_MLX90614 mlx = Adafruit_MLX90614();

/* Funções Auxiliares ------------------------------------------------------ */

// FUNÇÃO CRÍTICA: É aqui que você lê o seu sensor real
float lerTemperaturaDoSensor() {
    // COLOQUE AQUI O CÓDIGO DO SEU SENSOR
    // Exemplo: return mlx.readObjectTempC();
    // Exemplo Simples (analógico): return analogRead(34);
    
    // Retorno temporário (simulado) caso não tenha sensor conectado ainda:
    return 25.0; 
}

void setup_wifi() {
    delay(10);
    Serial.println();
    Serial.print("Conectando em ");
    Serial.println(ssid);
    WiFi.begin(ssid, password);
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
    }
    Serial.println("\nWiFi conectado");
}

void reconnect() {
    while (!client.connected()) {
        Serial.print("Tentando conexão MQTT...");
        // O ID do cliente deve ser único, se der erro de conexão tente mudar este nome
        if (client.connect("ESP32Client_G2gabrieltelles")) { 
            Serial.println("conectado");
        } else {
            Serial.print("falha, rc=");
            Serial.print(client.state());
            Serial.println(" tenta novamente em 5s");
            delay(5000);
        }
    }
}

/* Setup do Arduino -------------------------------------------------------- */
void setup() {
    Serial.begin(115200);
    
    // Inicializa sensor (exemplo)
    // mlx.begin(); 

    setup_wifi();
    client.setServer(mqtt_server, 1883);

    Serial.println("Sistema Iniciado: Edge Impulse + MQTT");
}

/* Loop Principal ---------------------------------------------------------- */
void loop() {
    // 1. Manter MQTT conectado
    if (!client.connected()) {
        reconnect();
    }
    client.loop();

    // 2. PREENCHER O BUFFER (A Mágica acontece aqui)
    // O modelo precisa de X amostras ao longo do tempo. Aqui coletamos elas.
    
    Serial.println("Amostrando dados...");
    
    for (size_t i = 0; i < EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE; i++) {
        // Inicia contagem de tempo para garantir a frequência correta
        uint64_t next_tick = micros() + (EI_CLASSIFIER_INTERVAL_MS * 1000);

        // LÊ O SENSOR REAL E GUARDA NO ARRAY
        features[i] = lerTemperaturaDoSensor();

        // Espera o tempo exato para a próxima leitura
        while (micros() < next_tick) {
            /* fica aqui esperando dar o tempo exato */
        }
    }

    // 3. RODAR A INFERÊNCIA (CLASSIFICAÇÃO)
    // Cria a estrutura de sinal apontando para o nosso array 'features' que acabamos de encher
    signal_t signal;
    int err = numpy::signal_from_buffer(features, EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE, &signal);
    if (err != 0) {
        Serial.printf("Erro ao criar sinal: %d\n", err);
        return;
    }

    ei_impulse_result_t result = { 0 };

    // Roda o classificador
    EI_IMPULSE_ERROR res = run_classifier(&signal, &result, false /* debug */);
    if (res != EI_IMPULSE_OK) {
        Serial.printf("ERR: Falha ao rodar classificador (%d)\n", res);
        return;
    }

    // 4. INTERPRETAR O RESULTADO E ENVIAR MQTT
    
    // Vamos descobrir qual label teve a maior pontuação
    String statusDetectado = "desconhecido";
    float maiorConfianca = 0.0;

    Serial.println("Resultados da inferência:");
    
    for (uint16_t i = 0; i < EI_CLASSIFIER_LABEL_COUNT; i++) {
        // Pega o nome (fogoContinuo, ambiente, etc) e o valor
        const char* label = ei_classifier_inferencing_categories[i];
        float valor = result.classification[i].value;

        Serial.printf("  %s: %.5f\n", label, valor);

        // Lógica: Se este valor for maior que o anterior, ele é o vencedor
        if (valor > maiorConfianca) {
            maiorConfianca = valor;
            statusDetectado = String(label);
        }
    }

    // Enviar para o MQTT apenas se tiver certeza razoável (ex: > 60%)
    if (maiorConfianca > 0.6) {
        Serial.print("Status Vencedor: ");
        Serial.println(statusDetectado);

        // Publica no MQTT no tópico "G2gabrieltelles"
        client.publish(topico_publicacao, statusDetectado.c_str());
    } else {
        Serial.println("Incerteza no resultado.");
    }

    // Aguarda um pouco antes da próxima análise
    delay(1000);
}