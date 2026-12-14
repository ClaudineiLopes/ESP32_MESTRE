# Diagrama de blocos da programação

O diagrama representa o firmware do ESP32 mestre, o painel no navegador e a
comunicação com os módulos escravos configurados.

```mermaid
flowchart TD
    CFG["config.h<br/>Wi-Fi, IP fixo e credenciais HTTP"]
    DEV["devices.h<br/>GPIOs, dispositivos e módulos escravos"]
    UI["web_page.h, web_script.h e web_style.h<br/>HTML, JavaScript e CSS embutidos"]
    FW["src/main.cpp<br/>Firmware do ESP32 mestre"]
    VALID["Validar configuração<br/>GPIOs, IDs e IPs"]
    BROWSER["Navegador<br/>Painel de automação"]
    SLAVES["Módulos escravos<br/>IP e ID definidos em devices.h"]
    GPIO["Saídas GPIO do mestre"]
    TOUCH["Sensores touch<br/>GPIO 12 e GPIO 14"]

    CFG --> FW
    DEV --> FW
    UI --> FW
    FW <-->|"Wi-Fi / HTTP"| BROWSER
    FW <-->|"HTTP: comandos e status"| SLAVES
    FW --> GPIO
    TOUCH --> FW

    subgraph START["Inicialização — setup()"]
        S1["Serial 115200"]
        S0["Validar configuração<br/>parar em caso de erro"]
        S2["Configurar saídas locais<br/>MASTER_DEVICES, GPIO 25 e 26"]
        S3["Preparar touch<br/>GPIO 12 e 14 como INPUT"]
        S4["Inicializar estados e timestamps<br/>dos módulos escravos"]
        S5["Configurar Wi-Fi em modo estação<br/>e IP fixo"]
        S6["Registrar rotas HTTP"]
        S7["Iniciar servidor na porta 80"]
        S1 --> S0 --> S2 --> S3 --> S4 --> S5 --> S6 --> S7
    end
    FW --> START
    VALID --> S0

    subgraph CYCLE["Execução contínua — loop()"]
        L1["Atender clientes HTTP"]
        L2["Verificar Wi-Fi<br/>reconectar a cada 5 s quando necessário"]
        L3["Ler touch GPIO 12<br/>debounce 50 ms"]
        L4["Toque confirmado?<br/>Alternar GPIO 25"]
        L5["Ler touch GPIO 14<br/>debounce 50 ms"]
        L6["Toque confirmado?<br/>Alternar GPIO 26"]
        L1 --> L2 --> L3 --> L4 --> L5 --> L6 --> L1
    end
    FW --> CYCLE
    L4 --> GPIO
    L6 --> GPIO

    subgraph HTTP["Rotas HTTP — todas protegidas por autenticação Basic"]
        AUTH{"Credenciais válidas<br/>e configuradas?"}
        DENY["Não autorizado ou configuração ausente<br/>desafiar autenticação / HTTP 503"]
        ROUTE{"Rota solicitada"}
        ROOT["GET /<br/>Gerar painel HTML"]
        ASSETS["GET /style.css e /app.js<br/>Enviar CSS e JavaScript"]
        STATUS["GET /api/status<br/>ou /status"]
        MASTER["POST /api/master/toggle"]
        SLAVE["POST /api/slave/toggle"]
        PULSE["POST /api/slave/pulse"]
        REPORT["POST /api/slave/status<br/>ou /updateSlaveStatus"]
        NOTFOUND["Rota desconhecida<br/>HTTP 404"]

        AUTH -->|Não| DENY
        AUTH -->|Sim| ROUTE
        ROUTE -->|"/"| ROOT
        ROUTE -->|"CSS / JavaScript"| ASSETS
        ROUTE -->|"/api/status"| STATUS
        ROUTE -->|"/api/master/toggle"| MASTER
        ROUTE -->|"/api/slave/toggle"| SLAVE
        ROUTE -->|"/api/slave/pulse"| PULSE
        ROUTE -->|"/api/slave/status"| REPORT
        ROUTE -->|outra| NOTFOUND
    end
    L1 --> HTTP
    BROWSER -->|"Requisição HTTP"| AUTH

    ROOT --> HTML["HTML dinâmico<br/>dispositivos locais e cartões dos escravos"]
    ASSETS --> RENDER["Navegador monta interface<br/>CSS responsivo e switches"]
    DEV --> HTML
    UI --> HTML
    HTML --> BROWSER
    RENDER --> BROWSER

    MASTER --> VALID_M{"Parâmetros válidos?<br/>GPIO permitido e status 0/1"}
    VALID_M -->|Não| ERR400["HTTP 400<br/>mensagem de erro"]
    VALID_M -->|Sim| WRITE_M["digitalWrite no GPIO local"]
    WRITE_M --> GPIO
    WRITE_M --> OK_M["HTTP 200"]

    SLAVE --> VALID_S{"ID e GPIO<br/>configurados e modo toggle?"}
    VALID_S -->|Não| ERR400
    VALID_S -->|Sim| FORWARD["Enviar POST /toggle<br/>com pino no corpo<br/>ao IP do escravo"]
    FORWARD --> REMOTE{"Resposta do escravo<br/>HTTP 2xx?"}
    REMOTE -->|Sim| OK_S["HTTP 200"]
    REMOTE -->|Não| ERR502["HTTP 502<br/>falha de comunicação"]
    FORWARD --> SLAVES

    PULSE --> VALID_P{"ID, GPIO e modo<br/>pulso configurados?"}
    VALID_P -->|Não| ERR400
    VALID_P -->|Sim| FORWARD_P["Encaminhar POST /pulse<br/>com pino e duração configurada<br/>timeouts: 500/750 ms"]
    FORWARD_P --> REMOTE_P{"Resposta do escravo<br/>HTTP 2xx?"}
    REMOTE_P -->|Sim| OK_P["HTTP 200"]
    REMOTE_P -->|Não| ERR502
    FORWARD_P --> SLAVES

    REPORT --> VALID_R{"ID, GPIO e status<br/>0/1 válidos?"}
    VALID_R -->|Não| ERR400
    VALID_R -->|Sim| SAVE["Atualizar estado em memória<br/>e timestamp de comunicação"]
    SAVE --> ONLINE["Módulo considerado online<br/>por até 5 s após o último relatório"]

    STATUS --> JSON["Gerar JSON<br/>m<gpio>, c<id> e e<id>_p<gpio>"]
    GPIO --> JSON
    SAVE --> JSON
    ONLINE --> JSON
    JSON --> BROWSER

    subgraph FRONT["Sincronização e comandos no navegador — app.js"]
        LOAD["Carregar painel"]
        POLL["Consultar /api/status<br/>a cada 1,5 s"]
        UPDATE["Atualizar estados dos GPIOs<br/>e disponibilidade dos escravos"]
        OFFLINE{"Escravo online?"}
        DISABLE["Exibir indisponível<br/>e desabilitar switches"]
        ENABLE["Habilitar switches<br/>e mostrar estados reportados"]
        TOGGLE{"Usuário altera um switch ou aciona pulso"}
        LOCALCMD["POST /api/master/toggle<br/>pino e status desejado"]
        REMOTECMD["POST /api/slave/toggle<br/>ID e GPIO"]
        PULSECMD["POST /api/slave/pulse<br/>ID e GPIO"]
        RESULT{"Comando teve sucesso?"}
        FEEDBACK["Mostrar sucesso"]
        ROLLBACK["Restaurar estado anterior<br/>e mostrar erro"]

        LOAD --> POLL --> UPDATE --> OFFLINE
        OFFLINE -->|Não| DISABLE
        OFFLINE -->|Sim| ENABLE
        DISABLE --> TOGGLE
        ENABLE --> TOGGLE
        TOGGLE -->|"Controle local"| LOCALCMD
        TOGGLE -->|"Controle remoto"| REMOTECMD
        TOGGLE -->|"Saída de pulso"| PULSECMD
        LOCALCMD --> RESULT
        REMOTECMD --> RESULT
        PULSECMD --> RESULT
        RESULT -->|Sim| FEEDBACK
        RESULT -->|Não| ROLLBACK
        FEEDBACK --> POLL
        ROLLBACK --> POLL
    end
    BROWSER --> FRONT
    POLL --> STATUS
    LOCALCMD --> MASTER
    REMOTECMD --> SLAVE
    PULSECMD --> PULSE
    OK_M --> RESULT
    OK_S --> RESULT
    OK_P --> RESULT
    ERR400 --> RESULT
    ERR502 --> RESULT
```

## Referência dos arquivos

- `src/main.cpp`: inicialização, loop, servidor HTTP, autenticação, estados,
  GPIOs e comunicação com escravos.
- `include/config.h`: rede Wi-Fi, IP fixo e credenciais.
- `include/config_validation.h`: validação de GPIOs e identificadores.
- `include/devices.h`: dispositivos locais/remotos e endereços dos escravos.
- `include/web_page.h`: geração do HTML do painel.
- `include/web_script.h`: atualização dos estados e envio de comandos.
- `include/web_style.h`: apresentação e responsividade do painel.

Os GPIOs 25 e 26 são alternados pelos sensores touch do mestre; os demais
dispositivos locais são definidos em `MASTER_DEVICES`. GPIO 12 também é pino de
strap de boot em ESP32 clássicos; valide o circuito e os reinícios na placa real.
