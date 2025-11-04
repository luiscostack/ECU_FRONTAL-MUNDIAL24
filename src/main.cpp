  #include <Arduino.h>

  /*
  * CÓDIGO UTILIZADO EM JUNDIAÍ NO DIA 04/03/2023
  * Estável, funcionando tudo com excessão da velocidade, aparentemente influenciado
  * pelos pinos do CAN
  */

  #define TFTSerial Serial2 
  #include "BluetoothSerial.h"
  BluetoothSerial SerialBT;

  #if !defined(CONFIG_BT_ENABLED) || !defined(CONFIG_BLUEDROID_ENABLED)
  #error Bluetooth is not enabled! Please run `make menuconfig` to and enable it
  #endif

  void read_bluetooth(){
    if (Serial.available()) {
      SerialBT.write(Serial.read());  //Permite que ao monitor serial envie mensagem para o dispositivo
    }
    if (SerialBT.available()) {
      Serial.write(SerialBT.read());  // Permite que o dispositivo envie mensagem para o monitor serial
    }
    delay(20);
  }

  //---------------------------------------------------------------------//

  //-----------------------definicoes para o Hall1 e 2-----------------------:
  int pin_hall_1 = 32;//39;
  int pin_hall_2 = 33;//STANDBY
  int velocidade_1_hall;
  int velocidade_2_hall;
  int tempo_crista;         //é o tempo entre uma crista e outra =mS =10^-6s
  int velocidade;           //so para ele fazer os calculos interno
  int circunferencia_pneu;  //Diametro do pneu//==pi*r^2 // em *10^-6 m
  int cristas_do_disco;
  int ultimo_envio_velocidade = 0;

  //---------------------------------------------------------------------//

  //-----------------------funcao Hall-----------------------//
  //Desconsiderar essa função por enquanto. PulseIn atrasa todo o programa
  float funcao_velocidade_hall(int pino) {//passa o pino do sensor que sera feito o calculo
    tempo_crista=0; //é o tempo entre uma crista e outra em microS =10^-6s
    velocidade=0;
    circunferencia_pneu = 500000 ;//Diametro do pneu//==2*pi*r // em *10^-6 m
    cristas_do_disco=12;
    tempo_crista = pulseIn(pino,HIGH,100);//,250000  
    tempo_crista = tempo_crista + pulseIn(pino,LOW,100);
    tempo_crista = tempo_crista * cristas_do_disco;//agora vai ser o tempo total de uma rotacao
    if(tempo_crista==0){//so para nao dar merda na divisao d/t pq ia tentar dividir por 0
      tempo_crista=1;
      circunferencia_pneu=0;
    }
    velocidade = circunferencia_pneu/tempo_crista;//vou ter uma volocidade em metros por segundos
    velocidade = velocidade*3.6;//transformando em km/h
    return velocidade;
  }

  void funcao_velocidade_1_hall(){
  static long ridgePeriod = 0;
  if (millis() - ultimo_envio_velocidade > 150){
    //static float velFiltered[2] = {0,0}, velNotFiltered[2] = {0,0};
    //ridgePeriod  = pulseIn(4, HIGH, 250000);//retorna em micros
    //ridgePeriod += pulseIn(4,  LOW, 250000);
    ridgePeriod = millis() - ridgePeriod;

    Serial.print("tempo: ");
    Serial.println(ridgePeriod);  
    // vel carro = vel pneu
    // vel pneu = w pneu * r pneu
    // w pneu = w disco = 2pi/T giro
    // vel carro = 3.6*2pi*Rpneu/T giro (em km/h)
    // vel carro = (3.6*2pi*0.2794/32)/T crista ou
    // vel carro = (3.6*2pi*0.2794/16)/T entre cristas ou
    // 3.6*2pi*0.2794/32 = 0.19749622216 = k
    // 3.6*2pi*0.2794/16 = 2k = 0.39499244432
    // T crista está em us, logo podemos multiplicar k por 10^6 para ter vel em km/h
    // vel = 197496.22216/rigdePeriod para tempo na crista 
    // vel = 394992.44432/rigdePeriod para tempo entre cristas
    ridgePeriod > 0 ? velocidade_1_hall  = 395/ridgePeriod : velocidade_1_hall = 0;
    if (velocidade_1_hall > 60){velocidade_1_hall = 60;}
    ridgePeriod = millis();
  }
  }

  void funcao_velocidade_2_hall(){
    velocidade_2_hall = funcao_velocidade_hall(pin_hall_2);
  }
  //---------------------------------------------------------------------//

  //-----------------------definicoes botao Afogador-----------------------:
  int pin_botao_afogador=39;
  int botao_afogador;

  //---------------------------------------------------------------------//

  //-----------------------Função botao Afogador-----------------------:
  void funcao_botao_afogador(){
    botao_afogador = digitalRead(pin_botao_afogador);
    
  }

  //---------------------------------------------------------------------//


  //-----------------------definicoes Can-----------------------:
  //para o envio:
  #include <CAN.h> //Inclui a biblioteca CAN
  long int ultimo_envio_can = 0;

  //para o recebimento:
  int contador = 0;
  unsigned char mensagem_can[8];
  long ecu_frontal_rpm;
  int ecu_frontal_velocidade_3_hall;
  int ecu_frontal_tensao_bateria;
  int ecu_frontal_nivel_combustivel;
  int ecu_frontal_estado_cinto;
  int ecu_frontal_temperatura_cvt;
  int ecu_frontal_mensagem_box;
  int r;
  //---------------------------------------------------------------------//

  //-----------------------Funcões do Can-----------------------: 

  void funcao_recebimento_can(){
    int packetSize = CAN.parsePacket(); // Recebe o tamanho do pacote recebido, se nao tive fica 0

    if (packetSize) {// Se temos um pacote
      Serial.println("Recebido pacote. ");
      Serial.print("Pacote com id 0x");
      Serial.print(CAN.packetId(), HEX);

      //CAN.filter(id, mask);//PARA FILTRAR AS MENSAGENS RECEBIDAS
      
      if (CAN.packetRtr()) {   //se o pacote recebido é de requisição, indicamos o comprimento solicitado
        Serial.print(" e requsitou o comprimento ");
        Serial.println(CAN.packetDlc()); //obtem o DLC (Data Length Code, que indica o comprimento dos dados)
      } 
      else {
        Serial.print(" e comprimento "); 
        Serial.println(packetSize);  // aqui somente indica o comprimento recebido
        while (CAN.available()) {  //Imprime os dados somente se o pacote recebido não foi de requisição
          mensagem_can[contador]=CAN.read();
          contador=contador+1;
        }
        contador=0;

        if (CAN.packetId()== 0x01) {   // so vai entrar se o dado tiver o id do rpm
          ecu_frontal_rpm = (mensagem_can[1] << 8) + mensagem_can[2]; // convertendo de volta em inteiro os 8 primeiros bts e o resto do rpm
            
            SerialBT.println("RPM CAN: ");
            SerialBT.print(ecu_frontal_rpm); 
            
        }
        if (CAN.packetId()== 0x02) {   
          ecu_frontal_velocidade_3_hall = mensagem_can[1]; // 
            SerialBT.println("VELOCIDADE CAN: ");
            SerialBT.print(ecu_frontal_velocidade_3_hall); 
        }
        if (CAN.packetId()== 0x03) {   
          ecu_frontal_tensao_bateria = mensagem_can[1]; // 
        }
        if (CAN.packetId()== 0x04) {   
          ecu_frontal_nivel_combustivel = mensagem_can[1]; // 
        }
        if (CAN.packetId()== 0x05) {   
          ecu_frontal_estado_cinto = mensagem_can[1]; // 
        }
        if (CAN.packetId()== 0x06) {//(mensagem_can[0]== 0x06) {   
          ecu_frontal_temperatura_cvt = mensagem_can[1]; // 
        }
        if (CAN.packetId()== 0x07) {//(mensagem_can[0]== 0x06) {   
          ecu_frontal_mensagem_box = mensagem_can[0]; // 
        }
        
    }
  }
  } 

  void funcao_envio_can(){
    //-------------------- Construcoes dos buffers----------------------------- 
    // recebe da ecu traseira//buffer_rpm[0] = rpm >> 8 ; //fazendo a separacao do rpm em dois bytes para o envio pelo can
    // recebe da ecu traseira//buffer_rpm[1] = rpm - buffer_rpm[0] << 8;   //O operador de deslocamento a esquerda << faz os bits do operando à esquerda do operador serem deslocados a esquerda pelo número de posições especificadas pelo operando à direita do operador.
    // recebe da ecu traseira//byte can_rpm[5] = {0x1, buffer_rpm[0], buffer_rpm[1]};//5 para 3 //é um byte pq exatamente o can so transmite 8 bits
    // recebe da ecu traseira//byte can_velocidade_3_hall[2] = {0x2, velocidade_3_hall};//3p2
    // recebe da ecu traseira//byte can_tensao_bateria[2] = {0x3, tensao_bateria};
    // recebe da ecu traseira//byte can_nivel_combustivel[2] = {0x4, nivel_combustivel};
    // recebe da ecu traseira//byte can_estado_cinto[2] = {0x5, estado_cinto};
    
    //byte can_velocidade_1_hall[2] = {0x7, velocidade_1_hall};//3p2
    //byte can_velocidade_2_hall[2] = {0x8, velocidade_2_hall};//3p2
    //byte can_estado_botao_afogador[2] = {0x9, botao_afogador};
    
    //--------------------////////////////////////-----------------------------

    if (millis() - ultimo_envio_can > 150){    //send data: id = 0x00, standrad flame, data len = 8, stmp: data buf  
      CAN.beginPacket(0x07); //id 18 em hexadecimal   //id = 0x00, standrad flame, data len = 8, stmp: data buf
      CAN.write(velocidade_1_hall); // (prioridade, evento) //CAN.write(byte); caso n queira enviar um buffer e sim so um dado simples
      CAN.endPacket();//Serial.print("  RPM: ");//Serial.println(rpm);
      Serial.println("Pacote da velocidade 1 enviado");
  /*
      CAN.beginPacket(0x08); //id 18 em hexadecimal
      CAN.write(velocidade_2_hall);//(prioridade, evento)
      CAN.endPacket();
      Serial.println("Pacote da velocidade 2 enviado");
  */
      CAN.beginPacket(0x09); //id 18 em hexadecimal
      CAN.write(botao_afogador);//(prioridade, evento)
      CAN.endPacket();

    SerialBT.print("Botão:");
    SerialBT.println(botao_afogador);

  /*
      CAN.beginPacket(0x06); //id 18 em hexadecimal
      CAN.write(can_mensagem_box, 2);//(prioridade, evento)
      CAN.endPacket();
  */
      ultimo_envio_can = millis();
    }
  }

  //---------------------------------------------------------------------//
  //------------------------DEFINIÇÕES TACÔMETRO-------------------------//
  #include <Adafruit_NeoPixel.h>

  #define numero_de_leds 17     // N° de LEDS
  #define pin_tacometro 27 // PINO TACOMETRO

  float contando_ate_rpm = 0;
  int led_ativado=-1;
  int led_atual=0;
  int leds_on_atual=0;
  int leds_on_passado=0;
  int valor_de_rpm_por_led = (4200-1000)/17;

  Adafruit_NeoPixel objeto_tacometro(numero_de_leds, pin_tacometro, NEO_GRB + NEO_KHZ800); // inicialização do objeto do led alerta

  //------------------------------ TACÔMETRO--------------------------//
  void funcao_acender_led_correto(int led_ativado){
    if( (0<= led_ativado)and (led_ativado <=5)){
      objeto_tacometro.setPixelColor(led_ativado, objeto_tacometro.Color(0, 255, 0));   // acende os leds na cor verde
      objeto_tacometro.show();
    }
    if( (6<= led_ativado) and (led_ativado <=11)){
      objeto_tacometro.setPixelColor(led_ativado, objeto_tacometro.Color(255, 255, 0));   // acende os leds na cor amarela
      objeto_tacometro.show();
    }
    if( (12<= led_ativado) and (led_ativado <=16)){
      objeto_tacometro.setPixelColor(led_ativado, objeto_tacometro.Color(255, 0, 0));   // acende os leds na cor vermelha
      objeto_tacometro.show();
    }
  }

  void funcao_tacometro(){
    leds_on_atual = (ecu_frontal_rpm-1000)/valor_de_rpm_por_led;
    if (leds_on_atual>leds_on_passado){
      led_atual = leds_on_passado + 1;
      for(led_atual;led_atual<=leds_on_atual;led_atual++){
          funcao_acender_led_correto(led_atual);
      }
    }
    if (leds_on_atual<leds_on_passado){
      led_atual = leds_on_atual + 1;
      for(led_atual;led_atual<=leds_on_passado;led_atual++){
          objeto_tacometro.setPixelColor(led_atual, objeto_tacometro.Color(0, 0, 0));   // acende os leds na cor vermelha;
          objeto_tacometro.show();
      }
    }
    leds_on_passado = leds_on_atual;
  }

  void funcao_iniciar_tacometro(){
    
    for(int w=1;w<=2; w++){
      for(int i=0;i<=16;i++){
        funcao_acender_led_correto(i);
        delay(50);
      }
      for(int i=0;i<=16;i++ ){
        objeto_tacometro.setPixelColor(i, objeto_tacometro.Color(0, 0, 0));
        objeto_tacometro.show();
        delay(50);
      }
    }
  }

  //---------------------------------------------------------------------//
  //------------------------DEFINIÇÕES LED ALERTA-------------------------//
  #define pin_alerta 26  //PINO LED ALERTA
  #define NUMPIXELS 6 // NÚMERO DE LEDS 

  char receivedChar;// Variável usada para testes do código com bluetooth

  Adafruit_NeoPixel objeto_alerta(NUMPIXELS, pin_alerta, NEO_GRB + NEO_KHZ800);//Inicialização do objeto (ver o datasheet e ler a biblioteca pra entender o NEO_KHZ800)

  void alertbt (){
    
    objeto_alerta.clear(); // inicializa com os leds desligados
    receivedChar =(char)SerialBT.read();//Converter o dado recebido por bluetooth e converter para char
    
    if (Serial.available()) {
        SerialBT.write(Serial.read()); //monitor serial -> bluetooth
    }
    if (SerialBT.available()) {
      SerialBT.println(receivedChar); //valor recebido do bluetooth
    }
    switch (ecu_frontal_mensagem_box){
      case 'r':
        SerialBT.println("VA PARA O BOX");//Escreve no aplicativo BT
        for (int i = 0; i < NUMPIXELS; i++) {
        objeto_alerta.setPixelColor(i, objeto_alerta.Color(255, 0, 0));//escolhe a cor e qual led da tira vai acender
        objeto_alerta.show();   // Envia as cores de pixel atualizadas para o hardware
        }
      break;
      
      case 'y':
        SerialBT.println("ATENCAO");
        for (int i = 0; i < NUMPIXELS; i++) {
        objeto_alerta.setPixelColor(i, objeto_alerta.Color(255, 255, 0));
        objeto_alerta.show(); 
        }
        break;
      case 'g':
        SerialBT.println("ACELERE");
        for (int i = 0; i < NUMPIXELS; i++){
        objeto_alerta.setPixelColor(i, objeto_alerta.Color(0, 255, 0));
        objeto_alerta.show();   
        }      
      break;

      case 'p':
        SerialBT.println("DEVAGAR");
        for (int i = 0; i < NUMPIXELS; i++) {
        objeto_alerta.setPixelColor(i, objeto_alerta.Color(148, 0, 211));
        objeto_alerta.show();   
        }
      break;    

      case 'b':
        SerialBT.println("ABASTEÇA");
        for (int i = 0; i < NUMPIXELS; i++) {
        objeto_alerta.setPixelColor(i, objeto_alerta.Color(0, 0, 255));
        objeto_alerta.show();  
        }
      break; 
      case 'o':
      SerialBT.println("OFF");
        for (int i = 0; i < NUMPIXELS; i++) {
        objeto_alerta.setPixelColor(i, objeto_alerta.Color(0, 0, 0));
        objeto_alerta.show();  
        }
      break; 
    }
  }


  //-------------------------DISPLAY---------------------------------------//
  // XPTO #include  <Nextion.h>   //biblioteca Nextion
  //#include <SoftwareSerial.h>
  //#define RX_TFT 16
  //#define TX_TFT 17
  // XPTO NexPage page0 = NexPage(0, 0, "page0");
  //SoftwareSerial TFTSerial(RX_TFT, TX_TFT);

  //------------------------------PÁGINA 2 (CVT)----------------------------
  //------------------------- Declaração de Objetos ------------------------

  // XPTO NexPage page2 = NexPage(2, 0, "page2");
                      //page id:0, id componente:1, nome do componente: "bt0"
  // XPTO NexProgressBar bar_temp1 = NexProgressBar(2, 1, "j0");

  int     bar_temp = 0;

  void pagina_2 (){
    ecu_frontal_temperatura_cvt = random(1,70);
        TFTSerial.print("t5.txt=");
        TFTSerial.write(0x22);
        TFTSerial.print(ecu_frontal_temperatura_cvt);
        TFTSerial.write(0x22);
        TFTSerial.write(0xff);
        TFTSerial.write(0xff);
        TFTSerial.write(0xff);
      
  
  // XPTO     bar_temp1.setValue(bar_temp);
  // XPTO     bar_temp = map(ecu_frontal_temperatura_cvt, 10, 60, 0, 100);
      
  }

  //---------------------- PÁGINA 1---------------------- 
  /// XPTO NexPage page1 = NexPage(1, 0, "page1");
                      //page id:0, id componente:1, nome do componente: "bt0"
  void pagina_1 (){

      //---------------------TENSÃO BATERIA-----------------------
      if (ecu_frontal_tensao_bateria == 1){
        TFTSerial.print("j2.val=");
        TFTSerial.print(100);
        TFTSerial.write(0xff);
        TFTSerial.write(0xff);
        TFTSerial.write(0xff);
      }
      else {
        TFTSerial.print("j2.val=");
        TFTSerial.print(0);
        TFTSerial.write(0xff);
        TFTSerial.write(0xff);
        TFTSerial.write(0xff);     
      }
      //------------------------COMBUSTÍVEL------------------------
      if (ecu_frontal_nivel_combustivel == 1){
        TFTSerial.print("j3.val=");
        TFTSerial.print(100);
        TFTSerial.write(0xff);
        TFTSerial.write(0xff);
        TFTSerial.write(0xff);
      }
      else {
        TFTSerial.print("j3.val=");
        TFTSerial.print(0);
        TFTSerial.write(0xff);
        TFTSerial.write(0xff);
        TFTSerial.write(0xff);     
      }
      
      //----------------------------CINTO--------------------------
      
      if(ecu_frontal_estado_cinto == 1){
        TFTSerial.print("j4.val=");
        TFTSerial.print(100);
        TFTSerial.write(0xff);
        TFTSerial.write(0xff);
        TFTSerial.write(0xff);  
      }
      else if(ecu_frontal_estado_cinto == 0) {

        TFTSerial.print("j4.val=");
        TFTSerial.print(0);
        TFTSerial.write(0xff);
        TFTSerial.write(0xff);
        TFTSerial.write(0xff);
      }

      //------------------------TEMPERATURA------------------------
      if (ecu_frontal_temperatura_cvt > 64){
        
        TFTSerial.print("j6.val=");
        TFTSerial.print(100);
        TFTSerial.write(0xff);
        TFTSerial.write(0xff);
        TFTSerial.write(0xff);
      }
      
      else {

        TFTSerial.print("j6.val=");
        TFTSerial.print(0);
        TFTSerial.write(0xff);
        TFTSerial.write(0xff);
        TFTSerial.write(0xff);
      }

      //------------------------RPM------------------------
      ecu_frontal_rpm = random(1000, 4500);

        Serial.print("RPM:");
        Serial.println(ecu_frontal_rpm);

        TFTSerial.print("t2.txt=");
        TFTSerial.write(0x22);
        TFTSerial.print(ecu_frontal_rpm);
        TFTSerial.write(0x22);
        TFTSerial.write(0xff);
        TFTSerial.write(0xff);
        TFTSerial.write(0xff);
      //------------------------VELOCIDADE-------------------
        
        TFTSerial.print("t1.txt=");
        TFTSerial.write(0x22);
        //TFTSerial.print(velocidade_1_hall); //Descomentar essa linha para exibir a vel. diant no display
        TFTSerial.print(ecu_frontal_velocidade_3_hall); //Comentar essa linha para exibir vel tras no display
        TFTSerial.write(0x22);
        TFTSerial.write(0xff);
        TFTSerial.write(0xff);
        TFTSerial.write(0xff);

  }    
  //-----------------------definicoes Botao Tela-----------------------:
  int pin_botao_tela = 25;
  int estado_botao_tela, estado_anterior_botao_tela;
  int estado_tela = 1;
  int ultimo_envio_botao = 0;
  //---------------------------------------------------------------------//
  //-----------------------funcao Botao Tela-----------------------//
  void funcao_botao_tela(){
    if (millis() - ultimo_envio_botao > 10){
      estado_botao_tela = digitalRead(pin_botao_tela);
  // }

      if (estado_botao_tela == 0 and estado_anterior_botao_tela == 1 and estado_tela==2) { 
  // XPTO      page1.show();

  //------------------Tela principal ----------------
    TFTSerial.print("page");
    TFTSerial.write(0x20);
    TFTSerial.print(1);
    TFTSerial.write(0xff);
    TFTSerial.write(0xff);
    TFTSerial.write(0xff);
        estado_tela=1;
      }
      else if (estado_botao_tela == 0 and estado_anterior_botao_tela==1 and estado_tela==1) {
  // XPTO      page2.show();

      TFTSerial.print("page");
      TFTSerial.write(0x20);
      TFTSerial.print(0);
      TFTSerial.write(0xff);
      TFTSerial.write(0xff);
      TFTSerial.write(0xff);
        estado_tela=2;
      }
      estado_anterior_botao_tela = estado_botao_tela;

     if (millis() - ultimo_envio_botao > 100 ){//tempo para atualizar o display
        if (estado_tela == 1) pagina_1();
        if (estado_tela == 2) pagina_2();
        ultimo_envio_botao = millis();
     }
    }  
  }

  //---------------------------------------------------------------------//


  void setup() {

    TFTSerial.begin(115200);
    Serial.begin(115200);

  // XPTO  page0.show();

  //printa tela inicial

    TFTSerial.print("page");
    TFTSerial.write(0x20);
    TFTSerial.print(2);
    TFTSerial.write(0xff);
    TFTSerial.write(0xff);
    TFTSerial.write(0xff);

    delay(2000);  
    
    
    
    
    objeto_tacometro.begin();
    objeto_tacometro.show();  // inicializa com os leds do led alerta desligados
    objeto_alerta.begin(); // Inicializa NeoPixel a "tira" de led
    objeto_alerta.show();//zerando ledAlerta 
    funcao_iniciar_tacometro();
    // XPTO nexInit();  //inicializa o tft
    CAN.setPins(5,4);
      while (!Serial);
      Serial.println("Transmissor CAN");
      // Inicia o barramento CAN a 500 kbps
      if (!CAN.begin(250E3)) {
        Serial.println("Falha ao iniciar o controlador CAN"); //caso não seja possível iniciar o controlador
        while (1);
      }
    
    SerialBT.begin("ECU_frontal_Config_3"); //Bluetooth device name
    Serial.println("The device started, now you can pair it with bluetooth!");
    
    pinMode(pin_botao_tela, INPUT_PULLUP);
    pinMode(pin_hall_1, INPUT_PULLUP);  
    pinMode(pin_hall_2, INPUT_PULLUP);
    pinMode(pin_botao_afogador, INPUT);
    
  //  page1.show();

  //------------------Tela principal ----------------
    TFTSerial.print("page");
    TFTSerial.write(0x20);
    TFTSerial.print(0);
    TFTSerial.write(0xff);
    TFTSerial.write(0xff);
    TFTSerial.write(0xff);

    attachInterrupt(pin_hall_1, funcao_velocidade_1_hall, FALLING);
    //attachInterrupt(pin_hall_2, funcao_velocidade_2_hall, FALLING);
  }


  void loop() {
    //funcao_recebimento_can();
    //funcao_envio_can();
    //funcao_tacometro();
    //funcao_botao_afogador();
    ecu_frontal_velocidade_3_hall = random(1,99);
    delay(100);
    funcao_botao_tela();
    //alertbt();

    //SerialBT.print("Hall3: "); 
    //SerialBT.println(ecu_frontal_velocidade_3_hall);
    
    /*SerialBT.print ("rpm :");
    SerialBT.println (ecu_frontal_rpm);
    SerialBT.print ("Hall1 :");
    SerialBT.println (velocidade_1_hall);
    SerialBT.print ("Hall2: ");
    SerialBT.println (velocidade_2_hall);
    SerialBT.print ("CVT ");
    SerialBT.println (ecu_frontal_temperatura_cvt);
    SerialBT.print ("BATERIA: ");
    SerialBT.println (ecu_frontal_tensao_bateria);
    SerialBT.print("Nivel Combustível: ");
    SerialBT.println(ecu_frontal_nivel_combustivel);
    SerialBT.print("Cinto: ");
    SerialBT.println(ecu_frontal_estado_cinto);
    SerialBT.print("TEMPERATURA: ");
    SerialBT.println(ecu_frontal_temperatura_cvt);
    SerialBT.print("BOTÃO: ");*/
    //SerialBT.print("BOTÃO");
    //SerialBT.println(estado_botao_tela);
  // Serial.println (velocidade_2_hall);
    

    
  }