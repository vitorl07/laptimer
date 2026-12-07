#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ==========================================
// CONFIGURACAO DO OLED SSD1306 I2C
// ==========================================

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_ADDRESS 0x3C

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// ==========================================
// PINOS E LIMITES
// ==========================================

const uint8_t BTN_START = 2;
const uint8_t BTN_LAP = 3;
const uint8_t BTN_RESET = 4;
const uint8_t BUZZER = 8;
const uint8_t MAX_LAPS = 10;

// ==========================================
// CLASSE GERENCIADOR DE VOLTAS
// ==========================================

class GerenciadorVoltas {
private:
  unsigned long tempos[MAX_LAPS];
  uint8_t quantidade;

public:
  GerenciadorVoltas() : quantidade(0) {}

  void registrarVolta(unsigned long tempo) {
    if (quantidade < MAX_LAPS) {
      tempos[quantidade] = tempo;
      quantidade++;
    }
  }

  void limpar() {
    quantidade = 0;
  }

  uint8_t getQuantidade() const {
    return quantidade;
  }

  unsigned long getMelhorVolta() const {
    if (quantidade == 0) return 0;

    unsigned long melhor = tempos[0];

    for (uint8_t i = 1; i < quantidade; i++) {
      if (tempos[i] < melhor) {
        melhor = tempos[i];
      }
    }

    return melhor;
  }

  // Retorna a volta na posicao solicitada do ranking.
  // A ordenacao e feita manualmente com Bubble Sort.
  unsigned long getRanking(int posicao) const {
    if (posicao < 0 || posicao >= quantidade) {
      return 0;
    }

    unsigned long copia[MAX_LAPS];

    for (uint8_t i = 0; i < quantidade; i++) {
      copia[i] = tempos[i];
    }

    for (uint8_t i = 0; i < quantidade - 1; i++) {
      for (uint8_t j = 0; j < quantidade - i - 1; j++) {
        if (copia[j] > copia[j + 1]) {
          unsigned long auxiliar = copia[j];
          copia[j] = copia[j + 1];
          copia[j + 1] = auxiliar;
        }
      }
    }

    return copia[posicao];
  }
};

// ==========================================
// CLASSE CRONOMETRO
// ==========================================

class Cronometro {
private:
  bool ativo;
  unsigned long inicio;
  unsigned long tempoAcumulado;
  unsigned long ultimaMarca;
  GerenciadorVoltas gerenciador;

public:
  Cronometro()
    : ativo(false), inicio(0), tempoAcumulado(0), ultimaMarca(0) {}

  void iniciarOuPausar() {
    if (ativo) {
      tempoAcumulado += millis() - inicio;
      ativo = false;
    } else {
      inicio = millis();
      ativo = true;
    }
  }

  unsigned long getTempo() const {
    if (ativo) {
      return tempoAcumulado + millis() - inicio;
    }
    return tempoAcumulado;
  }

  bool estaAtivo() const {
    return ativo;
  }

  void registrarVolta() {
    if (!ativo) return;

    unsigned long tempoAtual = getTempo();
    unsigned long tempoVolta = tempoAtual - ultimaMarca;

    gerenciador.registrarVolta(tempoVolta);
    ultimaMarca = tempoAtual;
  }

  void resetar() {
    ativo = false;
    inicio = 0;
    tempoAcumulado = 0;
    ultimaMarca = 0;
    gerenciador.limpar();
  }

  uint8_t getQuantidadeVoltas() const {
    return gerenciador.getQuantidade();
  }

  unsigned long getMelhorVolta() const {
    return gerenciador.getMelhorVolta();
  }

  unsigned long getRanking(int posicao) const {
    return gerenciador.getRanking(posicao);
  }
};

// ==========================================
// OBJETO PRINCIPAL
// ==========================================

Cronometro cronometro;

// ==========================================
// CONTROLE DOS BOTOES E DEBOUNCE
// ==========================================

const uint8_t botoes[3] = { BTN_START, BTN_LAP, BTN_RESET };

bool estadoEstavel[3] = { HIGH, HIGH, HIGH };
bool ultimaLeitura[3] = { HIGH, HIGH, HIGH };
unsigned long ultimaMudanca[3] = { 0, 0, 0 };

const unsigned long TEMPO_DEBOUNCE = 40UL;

bool botaoPressionado(uint8_t indice) {
  bool leitura = digitalRead(botoes[indice]);

  if (leitura != ultimaLeitura[indice]) {
    ultimaMudanca[indice] = millis();
    ultimaLeitura[indice] = leitura;
  }

  if (millis() - ultimaMudanca[indice] >= TEMPO_DEBOUNCE) {
    if (leitura != estadoEstavel[indice]) {
      estadoEstavel[indice] = leitura;

      // Com INPUT_PULLUP, LOW significa botao pressionado.
      if (estadoEstavel[indice] == LOW) {
        return true;
      }
    }
  }

  return false;
}

// ==========================================
// FORMATACAO DO TEMPO
// ==========================================

void formatarTempo(unsigned long tempo, char *saida) {
  unsigned long centesimos = tempo / 10UL;
  unsigned long minutos = centesimos / 6000UL;
  unsigned long segundos = (centesimos / 100UL) % 60UL;
  unsigned long cent = centesimos % 100UL;

  // PSTR mantem a string de formato na memoria Flash do Uno.
  snprintf_P(
    saida,
    16,
    PSTR("%02lu:%02lu.%02lu"),
    minutos,
    segundos,
    cent
  );
}

// ==========================================
// BUZZER
// ==========================================

unsigned long buzzerAte = 0;
bool buzzerAtivo = false;

void emitirSom() {
  digitalWrite(BUZZER, HIGH);
  buzzerAte = millis() + 60UL;
  buzzerAtivo = true;
}

void atualizarBuzzer() {
  // Comparacao segura mesmo quando millis() sofre overflow.
  if (buzzerAtivo && (long)(millis() - buzzerAte) >= 0) {
    digitalWrite(BUZZER, LOW);
    buzzerAtivo = false;
  }
}

// ==========================================
// CONTROLE DA INTERFACE
// ==========================================

enum Tela {
  TELA_PRINCIPAL,
  TELA_RANKING
};

Tela telaAtual = TELA_PRINCIPAL;
unsigned long mensagemAte = 0;
bool mostrarMensagem = false;

// ==========================================
// TELA PRINCIPAL
// ==========================================

void mostrarTelaPrincipal() {
  char tempo[16];
  char melhor[16];

  formatarTempo(cronometro.getTempo(), tempo);
  formatarTempo(cronometro.getMelhorVolta(), melhor);

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println(F("LAP TIMER"));

  display.drawLine(0, 11, 127, 11, SSD1306_WHITE);

  display.setTextSize(2);
  display.setCursor(8, 17);
  display.println(tempo);

  display.setTextSize(1);
  display.setCursor(0, 43);
  display.print(F("VOLTA: "));
  display.println(cronometro.getQuantidadeVoltas());

  display.setCursor(0, 54);
  display.print(F("BEST: "));

  if (cronometro.getQuantidadeVoltas() > 0) {
    display.println(melhor);
  } else {
    display.println(F("--:--.--"));
  }

  display.setCursor(94, 0);
  if (cronometro.estaAtivo()) {
    display.print(F("RUN"));
  } else {
    display.print(F("STOP"));
  }

  if (mostrarMensagem && (long)(millis() - mensagemAte) < 0) {
    display.fillRect(25, 27, 78, 15, SSD1306_BLACK);
    display.drawRect(25, 27, 78, 15, SSD1306_WHITE);
    display.setCursor(31, 31);
    display.print(F("VOLTA OK"));
  }

  display.display();
}

// ==========================================
// TELA DO RANKING
// ==========================================

void mostrarRanking() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);

  display.println(F("TOP 3 VOLTAS"));
  display.drawLine(0, 11, 127, 11, SSD1306_WHITE);

  for (uint8_t i = 0; i < 3; i++) {
    display.setCursor(0, 19 + i * 14);
    display.print(i + 1);
    display.print(F(" - "));

    if (i < cronometro.getQuantidadeVoltas()) {
      char tempo[16];
      formatarTempo(cronometro.getRanking(i), tempo);
      display.println(tempo);
    } else {
      display.println(F("--:--.--"));
    }
  }

  display.setCursor(0, 55);
  display.print(F("START/RESET: VOLTAR"));
  display.display();
}

// ==========================================
// ERRO DE INICIALIZACAO DO OLED
// ==========================================

void indicarFalhaOLED() {
  Serial.println(F("FALHA ao inicializar o buffer do OLED."));
  Serial.println(F("A biblioteca tentou reservar 1024 bytes de SRAM."));
  Serial.println(F("Verifique a memoria global indicada pelo compilador."));

  pinMode(LED_BUILTIN, OUTPUT);

  // Pisca o LED L para indicar falha, sem depender do OLED.
  while (true) {
    digitalWrite(LED_BUILTIN, HIGH);
    delay(150);
    digitalWrite(LED_BUILTIN, LOW);
    delay(850);
  }
}

// ==========================================
// SETUP
// ==========================================

void setup() {
  Serial.begin(9600);

  for (uint8_t i = 0; i < 3; i++) {
    pinMode(botoes[i], INPUT_PULLUP);
  }

  pinMode(BUZZER, OUTPUT);
  digitalWrite(BUZZER, LOW);

  // Inicializa explicitamente o barramento I2C do Arduino Uno.
  Wire.begin();

  // 0x3C e o endereco usado pelo seu modulo, confirmado no teste.
  // O retorno false ocorre quando a biblioteca nao consegue alocar
  // o buffer de imagem na SRAM; nao e uma verificacao de dispositivo I2C.
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS, true, false)) {
    indicarFalhaOLED();
  }

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(2);
  display.setCursor(15, 22);
  display.println(F("LAP TIMER"));
  display.display();

  delay(1000);
}

// ==========================================
// LOOP PRINCIPAL
// ==========================================

unsigned long ultimaAtualizacao = 0;

void loop() {
  bool start = botaoPressionado(0);
  bool lap = botaoPressionado(1);
  bool reset = botaoPressionado(2);

  // ------------------------------------------
  // TELA DE RANKING
  // ------------------------------------------

  if (telaAtual == TELA_RANKING) {
    if (start || reset) {
      telaAtual = TELA_PRINCIPAL;
      emitirSom();
    }
  }

  // ------------------------------------------
  // TELA PRINCIPAL
  // ------------------------------------------

  else {
    if (start) {
      cronometro.iniciarOuPausar();
      emitirSom();

      Serial.println(
        cronometro.estaAtivo()
          ? F("Cronometro iniciado.")
          : F("Cronometro pausado.")
      );
    }

    if (lap) {
      if (cronometro.estaAtivo()) {
        if (cronometro.getQuantidadeVoltas() < MAX_LAPS) {
          cronometro.registrarVolta();
          mostrarMensagem = true;
          mensagemAte = millis() + 1000UL;
          emitirSom();
          Serial.println(F("Volta registrada!"));
        } else {
          mostrarMensagem = true;
          mensagemAte = millis() + 1000UL;
          emitirSom();
          Serial.println(F("Limite de voltas atingido."));
        }
      } else {
        // O botao LAP abre o ranking quando o cronometro esta pausado.
        telaAtual = TELA_RANKING;
        emitirSom();
      }
    }

    if (reset) {
      cronometro.resetar();
      mostrarMensagem = false;
      emitirSom();
      Serial.println(F("Cronometro reiniciado."));
    }
  }

  // ------------------------------------------
  // ATUALIZACAO DA INTERFACE
  // ------------------------------------------

  if (millis() - ultimaAtualizacao >= 50UL) {
    ultimaAtualizacao = millis();

    if (telaAtual == TELA_PRINCIPAL) {
      if (mostrarMensagem && (long)(millis() - mensagemAte) >= 0) {
        mostrarMensagem = false;
      }
      mostrarTelaPrincipal();
    } else {
      mostrarRanking();
    }
  }

  atualizarBuzzer();
}
