# ClimaSense

## Descrição

Este projeto implementa um sistema embarcado capaz de monitorar as condições ambientais, prever a temperatura futura utilizando um modelo de Inteligência Artificial embarcado e controlar automaticamente um ar condicionado integrado à plataforma Tuya Cloud.

O sistema utiliza um ESP32 como unidade de processamento, um sensor DHT22 para aquisição de temperatura e umidade, um display OLED para exibição das informações locais e a API da Tuya para enviar comandos ao ar condicionado.

A tomada de decisão é baseada na previsão da temperatura futura em vez da temperatura instantânea, permitindo um controle mais inteligente e reduzindo acionamentos desnecessários.

---

# Objetivos

O sistema possui como objetivos:

* Monitorar temperatura e umidade em tempo real.
* Prever a temperatura futura utilizando TensorFlow Lite Micro.
* Calcular uma temperatura de conforto baseada no histórico de medições.
* Decidir automaticamente quando ligar ou desligar o ar condicionado.
* Sincronizar continuamente o estado do equipamento com a Tuya Cloud.
* Exibir todas as informações em um display OLED.

---

# Arquitetura do Sistema

```
                DHT22
                  │
                  ▼
          Leitura dos sensores
                  │
                  ▼
      Pré-processamento dos dados
                  │
                  ▼
 TensorFlow Lite Micro (ESP32)
                  │
                  ▼
     Previsão da temperatura
                  │
                  ▼
 Cálculo da temperatura conforto
                  │
                  ▼
     Algoritmo de decisão
                  │
                  ▼
      API Tuya Cloud
                  │
                  ▼
      Controle do Ar Condicionado
```

---

# Hardware Utilizado

* ESP32
* Sensor DHT22
* Display OLED SSD1306 I2C
* Módulo WiFi integrado do ESP32
* Ar condicionado cadastrado na plataforma Tuya

---

# Bibliotecas Utilizadas

```
U8g2
Wire
DHTesp
WiFi
WiFiClientSecure
HTTPClient
ArduinoJson
mbedtls
TensorFlow Lite Micro
```

---


# Funcionamento

## 1. Inicialização

Durante a inicialização o sistema:

* inicializa o display;
* conecta ao WiFi;
* sincroniza o relógio com os servidores Tuya;
* solicita um Access Token;
* consulta o estado atual do ar condicionado;
* inicializa o TensorFlow Lite Micro;
* prepara os tensores do modelo.

---

## 2. Aquisição de Dados

A cada ciclo de execução são lidos:

* temperatura;
* umidade.

Também é calculado:

* variação da temperatura (delta);
* horário atual;
* histórico das últimas temperaturas.

---

## 3. Entrada do Modelo de IA

O modelo recebe cinco características.

| Variável | Descrição |
|----------|-----------|
| Bias | Valor constante |
| Hora | Hora decimal |
| Temperatura | Temperatura atual |
| Umidade | Umidade atual |
| Delta | Diferença entre duas leituras consecutivas |

Antes da inferência os dados são normalizados utilizando média e desvio padrão obtidos durante o treinamento.

```
x_normalizado = (x - média) / desvio
```

---

## 4. Inferência

O TensorFlow Lite Micro executa o modelo embarcado.

Resultado:

```
Temperatura prevista
```

---

## 5. Temperatura de Conforto

O sistema mantém um histórico de até 100 medições.

A temperatura de conforto é calculada como:

```
Conforto = média(histórico)
```

Esse valor é limitado entre:

```
23 °C
```

e

```
26 °C
```

---

## 6. Algoritmo de Decisão

A decisão utiliza três informações:

* temperatura prevista;
* temperatura de conforto;
* estado atual do ar condicionado.

Margem utilizada:

```
0.8 °C
```

Regras:

Se

```
Temperatura prevista >
Conforto + margem
```

o ar condicionado é ligado.

Se

```
Temperatura prevista <
Conforto - margem
```

o ar condicionado é desligado.

Caso contrário o estado é mantido.

---

# Comunicação com a Tuya

## Autenticação

A autenticação utiliza:

* Client ID
* Client Secret
* HMAC SHA256
* Access Token

O token é renovado automaticamente antes da expiração.

---

## Consulta de Estado

Endpoint utilizado:

```
GET
/v1.0/devices/{deviceId}/status
```

Informações consultadas:

* power
* mode
* temp
* wind

---

## Controle do Equipamento

O dispositivo utilizado pertence à categoria:

```
infrared_ac
```

Por isso o controle não é realizado através do DP `power`.

As funções disponíveis são:

| Código | Função |
|---------|---------|
| PowerOn | Liga o equipamento |
| PowerOff | Desliga o equipamento |
| T | Ajusta temperatura |
| M | Ajusta modo |
| F | Ajusta velocidade do ventilador |

Exemplo de comando para ligar:

```json
{
  "commands":[
    {
      "code":"PowerOn",
      "value":"PowerOn"
    }
  ]
}
```

Exemplo para desligar:

```json
{
  "commands":[
    {
      "code":"PowerOff",
      "value":"PowerOff"
    }
  ]
}
```

---

# Interface OLED

O display apresenta:

* temperatura atual;
* temperatura prevista;
* temperatura de conforto;
* tendência;
* estado do ar condicionado;
* decisão tomada.

Exemplo:

```
Temp : 31.5 C
Prev : 26.2 C
Conf : 24.0 C
Tend : -5.3
AC   : ON
```

---

# Comunicação Serial

O monitor serial registra:

* leituras do sensor;
* previsão da IA;
* temperatura de conforto;
* estado do ar condicionado;
* comandos enviados;
* respostas da Tuya;
* erros de comunicação.

Exemplo:

```
==========
Temp:     31.5 C
Umidade:  74.0 %
Prevista: 26.1 C
Conforto: 24.0 C
Tendencia:-5.4
AC:       LIGADO
Decisao:  LIGAR
```

---

# Fluxograma

```
Início
   │
   ▼
Conecta ao WiFi
   │
   ▼
Obtém Token Tuya
   │
   ▼
Lê DHT22
   │
   ▼
Atualiza histórico
   │
   ▼
Executa TensorFlow Lite
   │
   ▼
Calcula conforto
   │
   ▼
Consulta estado do ar
   │
   ▼
Decide ligar ou desligar
   │
   ▼
Envia comando para Tuya
   │
   ▼
Atualiza display
   │
   ▼
Repete continuamente
```

---

# Características do Sistema

* Controle preditivo baseado em Inteligência Artificial.
* Execução totalmente embarcada no ESP32.
* Modelo TensorFlow Lite Micro.
* Comunicação segura utilizando HTTPS.
* Autenticação via HMAC SHA256.
* Sincronização automática com a Tuya Cloud.
* Controle automático do ar condicionado.
* Interface local através de display OLED.
* Registro detalhado de eventos via Serial Monitor.

---

# Possíveis Melhorias

* Ajuste automático da temperatura de operação.
* Inclusão de sensores adicionais.
* Dashboard Web para monitoramento remoto.
* Registro histórico em banco de dados.
* Integração com MQTT.
* Controle baseado na ocupação do ambiente.
* Atualização OTA do firmware.
* Ajuste dinâmico da margem de conforto utilizando aprendizado contínuo.
