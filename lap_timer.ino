
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

Adafruit_SSD1306 display(128, 64, &Wire, -1);

// PINOS
const int START = 2;
const int LAP = 3;
const int RESET = 4;
const int BUZZER = 8;
const int MAX_LAPS = 10;

// GERENCIADOR DE VOLTAS
class GerenciadorVoltas {
private:
  unsigned long tempos[MAX_LAPS];
  int quantidade = 0;

public:
  void registrar(unsigned long tempo) {
    if (quantidade < MAX_LAPS) {
      tempos[quantidade] = tempo;
      quantidade++;
    }
  }

  void limpar() {
    quantidade = 0;
  }

  int getQuantidade() {
    return quantidade;
  }

  unsigned long getMelhor() {
    if (quantidade == 0) return 0;

    unsigned long melhor = tempos[0];

    for (int i = 1; i < quantidade; i++) {
      if (tempos[i] < melhor) {
        melhor = tempos[i];
      }
    }

    return melhor;
  }

  unsigned long getRanking(int posicao) {
    unsigned long copia[MAX_LAPS];

    for (int i = 0; i < quantidade; i++) {
      copia[i] = tempos[i];
    }

    for (int i = 0; i < quantidade - 1; i++) {
      for (int j = 0; j < quantidade - i - 1; j++) {
        if (copia[j] > copia[j + 1]) {
          unsigned long aux = copia[j];
          copia[j] = copia[j + 1];
          copia[j + 1] = aux;
        }
      }
    }

    return copia[posicao];
  }
};

// CRONOMETRO
class Cronometro {
private:
  bool ativo = false;
  unsigned long inicio = 0;
  unsigned long acumulado = 0;
  unsigned long ultimaVolta = 0;

  GerenciadorVoltas voltas;

public:
  void iniciarOuPausar() {
    if (ativo) {
      acumulado += millis() - inicio;
      ativo = false;
    } else {
      inicio = millis();
      ativo = true;
    }
  }

  unsigned long getTempo() {
    if (ativo) {
      return acumulado + millis() - inicio;
    }

    return acumulado;
  }

  void registrarVolta() {
    if (!ativo) return;

    unsigned long tempo = getTempo();

    voltas.registrar(tempo - ultimaVolta);
    ultimaVolta = tempo;
  }

  void resetar() {
    ativo = false;
    inicio = 0;
    acumulado = 0;
    ultimaVolta = 0;
    voltas.limpar();
  }

  bool estaAtivo() {
    return ativo;
  }

  int getQuantidade() {
    return voltas.getQuantidade();
  }

  unsigned long getMelhor() {
    return voltas.getMelhor();
  }

  unsigned long getRanking(int posicao) {
    return voltas.getRanking(posicao);
  }
};

Cronometro cronometro;

// CONTROLE DOS BOTOES
const int botoes[3] = {START, LAP, RESET};

bool estado[3] = {HIGH, HIGH, HIGH};
bool leituraAnterior[3] = {HIGH, HIGH, HIGH};

unsigned long tempoBotao[3] = {0, 0, 0};

bool pressionado(int indice) {
  bool leitura = digitalRead(botoes[indice]);

  if (leitura != leituraAnterior[indice]) {
    tempoBotao[indice] = millis();
    leituraAnterior[indice] = leitura;
  }

  if (millis() - tempoBotao[indice] >= 40) {
    if (leitura != estado[indice]) {
      estado[indice] = leitura;

      if (estado[indice] == LOW) {
        return true;
      }
    }
  }

  return false;
}

// FORMATACAO DO TEMPO
void formatarTempo(unsigned long tempo, char *saida) {
  unsigned long centesimos = tempo / 10;

  unsigned long minutos = centesimos / 6000;
  unsigned long segundos = (centesimos / 100) % 60;
  unsigned long cent = centesimos % 100;

  snprintf(saida, 16, "%02lu:%02lu.%02lu",
           minutos, segundos, cent);
}

// BUZZER
unsigned long tempoBuzzer = 0;
bool buzzerLigado = false;

void emitirSom() {
  digitalWrite(BUZZER, HIGH);
  tempoBuzzer = millis();
  buzzerLigado = true;
}

void atualizarBuzzer() {
  if (buzzerLigado && millis() - tempoBuzzer >= 60) {
    digitalWrite(BUZZER, LOW);
    buzzerLigado = false;
  }
}

// TELAS
bool ranking = false;
bool mensagem = false;

unsigned long tempoMensagem = 0;

void mostrarPrincipal() {
  char tempo[16];
  char melhor[16];

  formatarTempo(cronometro.getTempo(), tempo);
  formatarTempo(cronometro.getMelhor(), melhor);

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print("LAP TIMER");

  display.setCursor(94, 0);
  display.print(cronometro.estaAtivo() ? "RUN" : "STOP");

  display.drawLine(0, 11, 127, 11, SSD1306_WHITE);

  display.setTextSize(2);
  display.setCursor(8, 17);
  display.print(tempo);

  display.setTextSize(1);
  display.setCursor(0, 43);
  display.print("VOLTA: ");
  display.print(cronometro.getQuantidade());

  display.setCursor(0, 54);
  display.print("BEST: ");

  if (cronometro.getQuantidade() > 0) {
    display.print(melhor);
  } else {
    display.print("--:--.--");
  }

  if (mensagem && millis() - tempoMensagem < 1000) {
    display.fillRect(25, 27, 78, 15, SSD1306_BLACK);
    display.drawRect(25, 27, 78, 15, SSD1306_WHITE);
    display.setCursor(31, 31);
    display.print("VOLTA OK");
  }

  display.display();
}

void mostrarRanking() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);

  display.setCursor(0, 0);
  display.print("TOP 3 VOLTAS");

  display.drawLine(0, 11, 127, 11, SSD1306_WHITE);

  for (int i = 0; i < 3; i++) {
    display.setCursor(0, 19 + i * 14);
    display.print(i + 1);
    display.print(" - ");

    if (i < cronometro.getQuantidade()) {
      char tempo[16];
      formatarTempo(cronometro.getRanking(i), tempo);
      display.print(tempo);
    } else {
      display.print("--:--.--");
    }
  }

  display.setCursor(0, 55);
  display.print("START/RESET: VOLTAR");

  display.display();
}

// CONFIGURACAO
void setup() {
  for (int i = 0; i < 3; i++) {
    pinMode(botoes[i], INPUT_PULLUP);
  }

  pinMode(BUZZER, OUTPUT);

  Wire.begin();

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C, true, false)) {
    while (true) {}
  }

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(2);
  display.setCursor(15, 22);
  display.print("LAP TIMER");
  display.display();

  delay(1000);
}

// LOOP PRINCIPAL
unsigned long ultimaAtualizacao = 0;

void loop() {
  bool start = pressionado(0);
  bool lap = pressionado(1);
  bool reset = pressionado(2);

  if (ranking) {
    if (start || reset) {
      ranking = false;
      emitirSom();
    }
  } else {

    if (start) {
      cronometro.iniciarOuPausar();
      emitirSom();
    }

    if (lap) {
      if (cronometro.estaAtivo()) {
        if (cronometro.getQuantidade() < MAX_LAPS) {
          cronometro.registrarVolta();
          mensagem = true;
          tempoMensagem = millis();
        }

        emitirSom();
      } else {
        ranking = true;
        emitirSom();
      }
    }

    if (reset) {
      cronometro.resetar();
      mensagem = false;
      emitirSom();
    }
  }

  if (millis() - ultimaAtualizacao >= 50) {
    ultimaAtualizacao = millis();

    if (ranking) {
      mostrarRanking();
    } else {
      if (mensagem && millis() - tempoMensagem >= 1000) {
        mensagem = false;
      }

      mostrarPrincipal();
    }
  }

  atualizarBuzzer();
}
