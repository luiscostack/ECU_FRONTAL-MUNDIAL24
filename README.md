# ECU Frontal

Este repositório contém o código-fonte (firmware) para a **Unidade de Controle Eletrônico Frontal**, que atua como o sistema embarcado do Baja da equipe Car-Kará.

O projeto é construído em torno de um **ESP32** e integra comunicação via **CAN Bus**, **Bluetooth** e controle de interfaces de usuário (**LEDs** e **Display TFT**).

---

## Funcionalidades Principais

* **Comunicação CAN Bus:**
    * **Recebimento de dados** da ECU Traseira (RPM, Tensão, Combustível, Temperatura CVT, etc.).
    * **Envio de dados** da ECU Frontal (Velocidade, Status do Botão Afogador).
* **Comunicação Bluetooth:** Utiliza `BluetoothSerial` para debug e monitoramento em tempo real através de um aplicativo ou monitor serial.
* **Aquisição de Dados (Sensores):**
    * Leitura de **Velocidade** via Sensor Hall (pinos `pin_hall_1` e `pin_hall_2` - a função `pulseIn` foi desconsiderada por causar atraso).
    * Leitura do **Botão Afogador** (pino `pin_botao_afogador`).
* **Interface de Usuário:**
    * **Tacômetro / Shift Light:** Controle de **17 LEDs NeoPixel** para indicar a rotação do motor (`ecu_frontal_rpm`):
        * Verde (até 5º led)
        * Amarelo (6º ao 11º)
        * Vermelho (12º ao 16º)
    * **LED de Alerta:** Controle de **6 LEDs NeoPixel** para indicar mensagens de alerta recebidas via CAN (`ecu_frontal_mensagem_box`):
        * `r` (Box - Vermelho)
        * `y` (Atenção - Amarelo)
        * `g` (Acelere - Verde)
        * `p` (Devagar - Roxo)
        * `b` (Abasteça - Azul)
        * `o` (OFF - Desligado)
    * **Display TFT:** Comunicação via `Serial2` (`TFTSerial`) para exibir informações essenciais em duas páginas:
        * **Página 1 (Principal):** Velocidade, RPM, status de Tensão da Bateria, Nível de Combustível, Cinto de Segurança e Temperatura CVT (indicadores de barra).
        * **Página 2 (CVT):** Temperatura CVT detalhada.
    * **Controle de Tela:** Alterna entre as páginas do display TFT através do `pin_botao_tela`.

---

## Hardware Utilizado

| Componente | Detalhe/Pinos |
| :--- | :--- |
| **Microcontrolador** | ESP32 |
| **Display** | Display TFT/Nextion (comunicação serial `Serial2`). |
| **Comunicação CAN** | Módulo CAN Transceiver (pinos **5** e **4** - configurados via `CAN.setPins`). |
| **Sensores de Velocidade** | 2x Sensores de Efeito Hall (pinos **32** e **33**). |
| **Interface LED (NeoPixel)** | Tira de LED Adafruit NeoPixel (ou compatível WS2812B): |
| *Tacômetro* | 17 LEDs (pino **27**). |
| *LED de Alerta* | 6 LEDs (pino **26**). |
| **Botões** | Botão Afogador (pino **39**) e Botão de Troca de Tela (pino **25**). |
