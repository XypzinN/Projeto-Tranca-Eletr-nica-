// 1. Bibliotecas e Display
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_Fingerprint.h>

#define LARGURA_TELA 128
#define ALTURA_TELA 64

// Inicializa o display OLED via I2C (sem pino de reset)
Adafruit_SSD1306 display(LARGURA_TELA, ALTURA_TELA, &Wire, -1);


// 2. Pinos e Variáveis
const int PINO_RESET = 26;    // Botão para apagar todas as digitais
const int PINO_CADASTRO = 25; // Botão para cadastrar nova digital
const int PINO_ABERTURA = 27; // Saída para trava elétrica / relé
const int PINO_BUZZER = 14;   // Saída para aviso sonoro

const unsigned long TEMPO_RESET = 5000;    // Tempo pressionado para reset (5s)
const unsigned long TEMPO_CADASTRO = 2000; // Tempo pressionado para cadastro (2s)

// Variáveis de controle de tempo (sem travar o loop)
unsigned long tempoInicioReset = 0;
bool botaoResetPressionado = false;
bool acaoResetExecutada = false;

unsigned long tempoInicioCadastro = 0;
bool botaoCadastroPressionado = false;
bool acaoCadastroExecutada = false;

uint16_t id_cadastro_atual = 1; // Próxima posição livre na memória


// 3. Sensor Biométrico
#define RX_PIN 16
#define TX_PIN 17
HardwareSerial meuSerial(2); // Usa a porta UART2 do ESP32
Adafruit_Fingerprint finger = Adafruit_Fingerprint(&meuSerial);

void executarCadastro();
void verificarSensorContinuo();
void mostrarTelaInicial();


// 4. Alertas Sonoros
void bipSucesso() {
  // Dois bipes curtos
  digitalWrite(PINO_BUZZER, HIGH);
  delay(100);
  digitalWrite(PINO_BUZZER, LOW);
  delay(100);
  digitalWrite(PINO_BUZZER, HIGH);
  delay(100);
  digitalWrite(PINO_BUZZER, LOW);
}

void bipErro() {
  // Um bipe longo
  digitalWrite(PINO_BUZZER, HIGH);
  delay(800);
  digitalWrite(PINO_BUZZER, LOW);
}


// 5. Configuração Inicial
void setup() {
  Serial.begin(115200);
  while (!Serial);
  delay(100);

  // Inicia o OLED no endereço 0x3C
  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) { 
    Serial.println(F("Falha ao iniciar o display SSD1306"));
    for(;;);
  }
  
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.clearDisplay();
  display.setCursor(0, 0);
  display.print("Iniciando...");
  display.display();

  // Botões com pull-up interno (pressionado = LOW)
  pinMode(PINO_RESET, INPUT_PULLUP);
  pinMode(PINO_CADASTRO, INPUT_PULLUP);
  
  // Saídas iniciam desligadas
  pinMode(PINO_ABERTURA, OUTPUT);
  digitalWrite(PINO_ABERTURA, LOW);

  pinMode(PINO_BUZZER, OUTPUT);
  digitalWrite(PINO_BUZZER, LOW);

  // Inicia comunicação serial com o sensor AS608
  Serial.println("\n--- Inicializando Sistema Biométrico ---");
  meuSerial.begin(57600, SERIAL_8N1, RX_PIN, TX_PIN);
  finger.begin(57600);

  if (finger.verifyPassword()) {
    Serial.println("SUCESSO: Sensor AS608 encontrado!");
    mostrarTelaInicial();
  } else {
    Serial.println("ERRO: Sensor AS608 não encontrado. Verifique a fiação.");
    display.clearDisplay();
    display.setCursor(0, 0);
    display.print("Erro no Sensor!");
    display.setCursor(0, 16);
    display.print("Verifique os fios");
    display.display();
    bipErro();
    while (1) { delay(1); } // Trava o sistema se o sensor falhar
  }
}


// 6. Loop Principal
void loop() {
  int valor_botao_reset = digitalRead(PINO_RESET);
  int valor_botao_cadastro = digitalRead(PINO_CADASTRO);

  // Botão RESET: segurar 5s apaga todas as digitais
  if (valor_botao_reset == LOW) {
    if (!botaoResetPressionado) {
      botaoResetPressionado = true;
      tempoInicioReset = millis();
      acaoResetExecutada = false;
      Serial.println("\n[!] Botão RESET APERTADO! Segure por 5s para APAGAR TUDO.");
      
      display.clearDisplay();
      display.setCursor(0, 0);
      display.print("Segure 5s para");
      display.setCursor(0, 16);
      display.print("APAGAR TUDO");
      display.display();
      
    } else if (!acaoResetExecutada && (millis() - tempoInicioReset >= TEMPO_RESET)) {
      acaoResetExecutada = true;
      Serial.println("Tempo atingido! Limpando banco de dados...");
      
      display.clearDisplay();
      display.setCursor(0, 0);
      display.print("Limpando banco..");

      uint8_t resultado = finger.emptyDatabase(); // Apaga memória do sensor
      display.setCursor(0, 16);
      if (resultado == FINGERPRINT_OK) {
        Serial.println("SUCESSO: Todas as digitais apagadas!");
        id_cadastro_atual = 1; 
        display.print("Banco APAGADO!");
        bipSucesso();
      } else {
        Serial.println("ERRO ao apagar banco de dados.");
        display.print("ERRO ao apagar");
        bipErro();
      }
      display.display();
      delay(2500);
      mostrarTelaInicial();
    }
  } else {
    // Cancela se soltar antes de 5s
    if (botaoResetPressionado && !acaoResetExecutada) {
      Serial.println("[!] Botão RESET SOLTO antes da hora. Ação cancelada.");
      mostrarTelaInicial(); 
    }
    botaoResetPressionado = false;
  }

  // Botão CADASTRO: segurar 2s inicia novo cadastro
  if (valor_botao_cadastro == LOW) {
    if (!botaoCadastroPressionado) {
      botaoCadastroPressionado = true;
      tempoInicioCadastro = millis();
      acaoCadastroExecutada = false;
      Serial.println("\n[!] Botão CADASTRO APERTADO! Segure 2s para cadastrar.");
      
      display.clearDisplay();
      display.setCursor(0, 0);
      display.print("Segure 2s para");
      display.setCursor(0, 16);
      display.print("CADASTRAR");
      display.display();
      
    } else if (!acaoCadastroExecutada && (millis() - tempoInicioCadastro >= TEMPO_CADASTRO)) {
      acaoCadastroExecutada = true;
      executarCadastro(); 
    }
  } else {
    // Cancela se soltar antes de 2s
    if (botaoCadastroPressionado && !acaoCadastroExecutada) {
      Serial.println("[!] Botão CADASTRO SOLTO antes da hora. Ação cancelada.");
      mostrarTelaInicial();
    }
    botaoCadastroPressionado = false;
  }

  // Leitura contínua quando nenhum botão está pressionado
  if (valor_botao_cadastro == HIGH && valor_botao_reset == HIGH) {
    verificarSensorContinuo();
  }

  delay(50); 
}


// 7. Tela e Validação de Acesso
void mostrarTelaInicial() {
  display.clearDisplay();
  display.setCursor(0, 0);
  display.print("Sistema Pronto");
  display.setCursor(0, 16);
  display.print("Aproxime o dedo");
  display.display();
}

void verificarSensorContinuo() {
  uint8_t p = finger.getImage(); // Captura imagem do dedo
  if (p != FINGERPRINT_OK) return; // Sai se não houver dedo no sensor

  Serial.println("\n[!] Dedo detectado! Validando...");
  display.clearDisplay();
  display.setCursor(0, 0);
  display.print("Validando...");
  display.display();

  // Converte imagem em template numérico
  p = finger.image2Tz();
  if (p != FINGERPRINT_OK) {
    Serial.println("Erro na conversão da imagem.");
    display.setCursor(0, 16);
    display.print("Erro de Leitura");
    display.display();
    bipErro();
    delay(1000);
    mostrarTelaInicial();
    return;
  }

  // Busca digital no banco do sensor
  p = finger.fingerFastSearch();
  
  display.clearDisplay();
  display.setCursor(0, 0);
  
  if (p == FINGERPRINT_OK) {
    // Digital válida: aciona saída por 3 segundos
    Serial.print("SUCESSO! Acesso Permitido. ID: #"); 
    Serial.println(finger.fingerID);
    
    display.print("Acesso Permitido");
    display.setCursor(0, 16);
    display.print("ID: #");
    display.print(finger.fingerID);
    display.display();
    
    bipSucesso();
    
    digitalWrite(PINO_ABERTURA, LOW);
    delay(3000);
    digitalWrite(PINO_ABERTURA, HIGH);
    
  } else {
    // Digital não reconhecida
    Serial.println("Acesso Negado: Digital não cadastrada.");
    
    display.print("Acesso NEGADO!");
    display.setCursor(0, 16);
    display.print("Nao cadastrado");
    display.display();
    
    bipErro();
    delay(1500); 
  }
  
  mostrarTelaInicial();
}


// 8. Rotina de Cadastro
void executarCadastro() {
  display.clearDisplay();
  display.setCursor(0, 0);
  display.print("Modo Cadastro");
  display.setCursor(0, 16);
  display.print("ID: "); display.print(id_cadastro_atual);
  display.display();
  delay(1500);

  Serial.println("\n--- [Modo Cadastro Iniciado] ---");
  
  // Aguarda a primeira leitura do dedo
  display.clearDisplay();
  display.setCursor(0, 0);
  display.print("Encoste o dedo");
  display.setCursor(0, 16);
  display.print("no sensor...");
  display.display();
  
  int p = -1;
  while (p != FINGERPRINT_OK) {
    p = finger.getImage();
    if (p != FINGERPRINT_NOFINGER && p != FINGERPRINT_OK) {
      Serial.println("Erro ao capturar imagem. Operação cancelada.");
      display.clearDisplay();
      display.setCursor(0, 0);
      display.print("Erro de captura!");
      display.display();
      bipErro();
      delay(1500);
      mostrarTelaInicial();
      return;
    }
    delay(50); 
  }

  // Salva primeira leitura no Buffer 1
  p = finger.image2Tz(1);
  if (p != FINGERPRINT_OK) {
    mostrarTelaInicial();
    return;
  }

  // Solicita remoção do dedo e aguarda a retirada
  Serial.println("Remova o dedo do sensor...");
  display.clearDisplay();
  display.setCursor(0, 0);
  display.print("Dedo lido!");
  display.setCursor(0, 16);
  display.print("Remova o dedo...");
  display.display();
  
  digitalWrite(PINO_BUZZER, HIGH); delay(50); digitalWrite(PINO_BUZZER, LOW);
  delay(2000); 
  
  p = 0;
  while (p != FINGERPRINT_NOFINGER) {
    p = finger.getImage();
    delay(50); 
  }

  // Aguarda a segunda leitura para confirmação
  Serial.println("Encoste o MESMO dedo novamente para confirmar...");
  display.clearDisplay();
  display.setCursor(0, 0);
  display.print("Encoste o MESMO");
  display.setCursor(0, 16);
  display.print("dedo novamente..");
  display.display();
  
  p = -1;
  while (p != FINGERPRINT_OK) {
    p = finger.getImage();
    delay(50); 
  }

  // Salva segunda leitura no Buffer 2
  p = finger.image2Tz(2);
  if (p != FINGERPRINT_OK) {
    mostrarTelaInicial();
    return;
  }

  // Compara os dois buffers e cria o modelo final
  p = finger.createModel();
  if (p == FINGERPRINT_OK) {
    Serial.println("As duas leituras batem! Modelo criado com sucesso.");
  } else {
    Serial.println("Erro: As leituras não coincidem. Tente de novo.");
    display.clearDisplay();
    display.setCursor(0, 0);
    display.print("As digitais nao");
    display.setCursor(0, 16);
    display.print("batem! Tente nov");
    display.display();
    bipErro();
    delay(2000);
    mostrarTelaInicial();
    return;
  }

  // Grava na memória do sensor e avança o próximo ID
  p = finger.storeModel(id_cadastro_atual);
  
  display.clearDisplay();
  display.setCursor(0, 0);
  if (p == FINGERPRINT_OK) {
    Serial.print("SUCESSO! Digital salva na memória do sensor no ID: ");
    Serial.println(id_cadastro_atual);
    display.print("Salvo com Exito!");
    display.setCursor(0, 16);
    display.print("No ID: "); display.print(id_cadastro_atual);
    bipSucesso();
    id_cadastro_atual++; 
  } else {
    Serial.println("Erro ao gravar digital na memória.");
    display.print("Erro ao gravar!");
    bipErro();
  }
  display.display();
  
  delay(2500); 
  Serial.println("Saindo do modo de cadastro...");
  mostrarTelaInicial();
}
