# Automação Residencial com ESP32

## Visão geral

O ESP32 mestre hospeda o painel web e a API de controle. O navegador envia todos os
comandos ao mestre; para um dispositivo remoto, o mestre encaminha a solicitação ao
escravo configurado. Isso mantém o painel na mesma origem e dispensa chamadas
cross-origin do navegador.

O mestre também recebe dos escravos atualizações de estado, monitora sua
disponibilidade e lê dois botões físicos com debounce de 50 ms.

Veja o [diagrama de blocos da programação](./DIAGRAMA_BLOCOS.md) para o fluxo
completo do firmware, painel web e comunicação com os escravos.
Para visualizar as dependências entre arquivos e o fluxo de compilação, consulte
o [mapa de dependências (PNG)](./MAPA_DEPENDENCIAS.png).

## Arquivos do projeto

- `src/main.cpp`: único arquivo-fonte do firmware.
- `include/config.h`: credenciais e configuração de rede/autenticação.
- `include/config_validation.h`: validação de GPIOs de saída e duplicidades.
- `include/devices.h`: nomes, cômodos, GPIOs e lista de módulos escravos.
- `include/web_page.h`: estrutura HTML e geração das linhas do painel.
- `include/web_style.h`: CSS responsivo e estados de foco/acessibilidade.
- `include/web_script.h`: JavaScript para sincronização e envio de comandos.
- `platformio.ini`: placa e framework usados no build.
- `.github/workflows/firmware.yml`: testes nativos e build do firmware em CI.
- `test/`: testes nativos das regras de GPIO e dos cartões HTML.
- `data/`: pasta reservada ao filesystem SPIFFS do PlatformIO; normalmente fica vazia,
  porque a interface web é servida diretamente do firmware.

## Configuração

### Wi-Fi e rede

Edite `include/config.h` para definir `WIFI_SSID`, `WIFI_PASSWORD`, `WIFI_IP_MESTRE`,
`WIFI_GATEWAY` e `WIFI_SUBNET`. As credenciais são lidas diretamente desse arquivo;
não há cópia delas no sketch.

Antes de usar o painel, defina também `WEB_AUTH_USERNAME` e `WEB_AUTH_PASSWORD`
com valores não vazios e fortes. O firmware recusa as requisições com HTTP 503
enquanto essas credenciais não forem configuradas. Não reutilize a senha do Wi-Fi.

### Dispositivos e módulos escravos

Edite `include/devices.h`. `MASTER_DEVICES` é uma lista de estruturas com GPIO,
cômodo e nome do dispositivo. Cada entrada de `SLAVE_MODULES` contém também sua
própria lista `devices`, que pode ter quantidade e descrição diferentes.

`SLAVE_MODULES` é uma lista dinâmica de módulos, cada qual definido por um ID e um
endereço IP:

```cpp
const std::vector<SlaveConfig> SLAVE_MODULES = {
    {101, IPAddress(192, 168, 1, 101), {
        {2, "Quarto", "Iluminação", DeviceMode::Toggle, 0},
        {4, "Quarto", "Televisão", DeviceMode::Toggle, 0},
    }},
    {102, IPAddress(192, 168, 1, 102), {
        {5, "Quarto", "Iluminação", DeviceMode::Toggle, 0},
        {6, "Quarto", "Garagem", DeviceMode::Toggle, 0},
    }},
};
```

Para operar sem escravos, deixe a lista vazia:

```cpp
const std::vector<SlaveConfig> SLAVE_MODULES = {};
```

Cada ID deve ser único e corresponder ao último octeto do IP configurado. O
firmware valida essa regra, os IPs duplicados e os GPIOs de saída repetidos ou
incompatíveis com o ESP32; diante de configuração inválida, registra o problema
no Serial e não inicia o servidor. Para incluir ou remover módulos, edite essa
lista; para alterar os controles de um módulo, edite sua lista `devices`. O
estado e os horários de comunicação são dimensionados com base nas configurações
de cada módulo.

## Hardware

Os GPIOs de controle são os definidos em `MASTER_DEVICES` e nas listas
`devices` de cada entrada de `SLAVE_MODULES`.
Os sensores touch locais usam GPIO 12 e 14 como entrada e alternam as saídas
GPIO 25 e 26, respectivamente, com debounce de 50 ms. As saídas 25 e 26 são
inicializadas em nível baixo. GPIO 12 também é pino de strap de boot em placas
ESP32 clássicas: confira o esquema da placa e o circuito conectado, e valide
reinicializações com o hardware final. O aviso do firmware não substitui esse
teste elétrico. Confira as restrições da placa antes de alterar as listas.

## API HTTP

- `GET /`: painel web.
- `GET /api/status` (alias legado: `GET /status`): estado em JSON, sem cache.
- `POST /api/master/toggle`, formulário `pino=<gpio>&status=<0|1>`: define o estado
  de um dispositivo local.
- `POST /api/slave/toggle`, formulário `esp=<id>&pino=<gpio>`: o mestre encaminha
  o comando ao escravo pela rota `POST /toggle`, enviando `pino=<gpio>` no corpo.
- `POST /api/slave/pulse`, formulário `esp=<id>&pino=<gpio>`: para uma saída
  configurada como `DeviceMode::Pulse`, encaminha `POST /pulse` ao escravo com
  `pino` e `duracao` definidos na configuração do mestre (de 1 a 10000 ms).
- `POST /api/slave/status`, parâmetros
  `esp=<id>&pino=<gpio>&status=<0|1>` no corpo: registra o estado comunicado pelo escravo.
  A rota `/updateSlaveStatus` continua disponível como alias para compatibilidade.

Os endpoints remotos `POST /toggle` e `POST /pulse` do escravo devem responder
com HTTP 2xx quando aceitarem o comando. O encaminhamento é síncrono; o mestre
recusa imediatamente comandos remotos quando está desconectado do Wi-Fi e usa
timeouts de 500 ms para conexão e 750 ms para resposta. Os escravos reportam
periodicamente seus estados ao mestre por `POST /updateSlaveStatus`; após
5 segundos sem atualização, o painel os mostra como offline e desabilita seus
controles.

Exemplo de resposta de status para um módulo configurado:

```json
{
  "m2": 1,
  "m4": 0,
  "c101": 1,
  "e101_p2": 1,
  "e101_p4": 0
}
```

- `m<gpio>`: estado do GPIO no mestre.
- `c<id>`: disponibilidade do módulo escravo.
- `e<id>_p<gpio>`: último estado reportado para o GPIO do escravo.

Sem módulos configurados, o JSON contém somente os dispositivos do mestre e o
painel não renderiza cartões de escravos.

## Interface

O painel apresenta cômodo, nome e GPIO de cada dispositivo, além de texto de estado.
Os controles têm rótulos acessíveis, foco de teclado visível e área de toque ampliada.
O layout usa uma coluna em telas estreitas e duas colunas em telas maiores. CSS e
JavaScript são servidos localmente pelo próprio ESP32.

## Compilação e uso

O projeto usa o ambiente `esp32dev` definido em `platformio.ini`. Compile e carregue
com o PlatformIO após configurar `include/config.h` e `include/devices.h`.
Depois, conecte o mestre à rede e acesse o IP configurado em `WIFI_IP_MESTRE` pelo
navegador. O navegador solicitará usuário e senha por HTTP Basic.

A interface não depende da imagem SPIFFS: os recursos HTML, CSS e JavaScript são
embutidos no firmware. A pasta `data/` é mantida para compatibilidade com o
PlatformIO e pode receber arquivos futuros, mas não é necessária para o painel
atual. Os arquivos de estilo e script próprios são servidos pelo mestre sem
dependência de CDN; o link textual de contato, se usado, ainda requer internet.

Todas as rotas do mestre, incluindo os relatórios dos escravos, exigem autenticação.
O mestre encaminha a mesma autenticação aos endpoints remotos `/toggle` e
`/pulse` do módulo escravo. Para que o controle funcione, os valores de
`WEB_AUTH_USERNAME` e `WEB_AUTH_PASSWORD` devem ser iguais em todos os módulos
que reportam status ao mestre.

HTTP Basic não criptografa o tráfego. Use somente em uma rede confiável e não
exponha o servidor diretamente à internet; para acesso externo, use uma VPN ou
uma camada HTTPS apropriada.

## Testes e compilação automatizada

Com PlatformIO instalado, execute os testes nativos e compile o firmware:

```sh
pio test -e native
pio run -e esp32dev
```

O workflow do GitHub Actions executa os dois comandos em cada push e pull
request. A plataforma Espressif32 está fixada na versão `7.1.3` para tornar os
builds mais reproduzíveis. Os testes nativos cobrem validação de GPIO e geração
de cartões para múltiplos módulos; a compilação não substitui a validação do
circuito em hardware.


Read , lines 1 to 260
Completed with input: {
  "path": "C:\\Users\\claud\\OneDrive\\Documents\\PlatformIO\\Projects\\ESP32_MESTRE\\include\\web_page.h",
  "view_range": [
    1,
    260
  ]
}

Read , lines 1 to 260
Completed with input: {
  "path": "C:\\Users\\claud\\OneDrive\\Documents\\PlatformIO\\Projects\\ESP32_MESTRE\\include\\web_script.h",
  "view_range": [
    1,
    260
  ]
}

Read , lines 1 to 260
Completed with input: {
  "path": "C:\\Users\\claud\\OneDrive\\Documents\\PlatformIO\\Projects\\ESP32_MESTRE\\include\\web_style.h",
  "view_range": [
    1,
    260
  ]
}

Abaixo está o comentário do funcionamento das principais funções e trechos dos arquivos solicitados.

Arquivos envolvidos:
- `include/config.h`
- `include/devices.h`
- `include/web_page.h`
- `include/web_script.h`
- `include/web_style.h`
- `src/main.cpp`

1) `include/config.h`

Esse arquivo concentra a configuração básica do sistema:
- `WIFI_SSID` e `WIFI_PASSWORD`: nome e senha da rede Wi‑Fi do ESP32.
- `WIFI_IP_MESTRE`, `WIFI_GATEWAY`, `WIFI_SUBNET`: endereço fixo do mestre e rede local.
- `WEB_AUTH_USERNAME` e `WEB_AUTH_PASSWORD`: credenciais da autenticação básica HTTP do painel.

Função lógica:
- O firmware usa esses valores para conectar ao Wi‑Fi e validar acesso ao painel web.
- Sem usuário/senha configurados, o código bloqueia requisições com erro 503.
- Isso é importante porque o acesso ao painel e às rotas de controle não podem ficar abertos.

Resumo:
- É o “arquivo de ambiente” do projeto.
- Define os dados essenciais para rede e autenticação.

2) `include/devices.h`

Esse arquivo descreve os dispositivos controlados.

Estruturas principais:
- `DeviceConfig`
  - `pin`: GPIO do dispositivo.
  - `room`: cômodo.
  - `name`: nome do equipamento.
- `SlaveConfig`
  - `id`: identificador do módulo escravo.
  - `ip`: endereço IP do módulo.

Arrays:
- `MASTER_DEVICES[]`
  - dispositivos conectados diretamente ao ESP32 mestre.
- `SLAVE_DEVICES[]`
  - dispositivos padrão dos módulos escravos.
- `SLAVE_MODULES`
  - lista dinâmica dos módulos ativos na rede.
  - Cada módulo contém `id` e `ip`.

Constantes:
- `MASTER_DEVICE_COUNT`
- `SLAVE_DEVICE_COUNT`
- `SLAVE_MODULE_COUNT`

Função lógica:
- O painel, o JSON de status e a validação de GPIO usam estos dados.
- Se você adicionar ou remover módulos, altera-se a estrutura “SLAVE_MODULES”.
- O mestre usa essa lista para mapear quais módulos existem e para saber onde mandar comandos.

Resumo:
- É o “modelo de dispositivos” do sistema.
- Define o que existe, onde está e como o software reconhece cada ponto de controle.

3) `include/web_page.h`

Este arquivo gera a página HTML do painel.

Funções:
- `escapeHtml(const char *value)`
  - Escapa caracteres especiais como `&`, `<`, `>`, `"`, `'`.
  - Evita que nomes de cômodos/dispositivos quebram a página HTML.
  - Protege contra injeção via textos do sistema.

- `appendDeviceRow(String &html, const DeviceConfig &device, bool isSlave, uint8_t slaveId)`
  - Cria a linha visual de cada dispositivo.
  - Monta:
    - cômodo
    - nome
    - GPIO
    - estado
    - switch (toggle)
  - Se for escravo, também inclui o ID do módulo e marca como “desabilitado” quando offline.
  - Gera `id` do estado e do controle:
    - `state_m2`
    - `state_e101_p2`
    - etc.

- `buildDashboardHtml()`
  - Monta a página inteira com:
    - cabeçalho
    - cartão do módulo mestre
    - cartões dos módulos escravos
    - lista de dispositivos
    - rodapé
    - inclusão do script `/app.js`
  - Também usa `MASTER_DEVICES` e `SLAVE_MODULES` para renderizar os controles dinamicamente.

Importante:
- O HTML é gerado no firmware e enviado pelo ESP32.
- A interface não depende de SPIFFS, apenas do código em memória do microcontrolador.

Resumo:
- Esse arquivo cria a interface visual do painel e cada botão/interação correspondente.

4) `include/web_script.h`

Este é o JavaScript que controla a UI em tempo real.

Funções principais:
- `showFeedback(message, isError = false)`
  - Exibe mensagem no painel (`#feedback`).
  - Se `isError` for verdadeiro, marca em vermelho.

- `setDeviceState(prefix, pin, value)`
  - Atualiza o texto do estado do dispositivo.
  - Exemplo: `Ligado` ou `Desligado`.

- `updateStatus()`
  - Faz polling em `/api/status` a cada 1,5 segundos.
  - Lê o JSON retornado pelo ESP32 com os estados dos GPIOs.
  - Atualiza:
    - badge ONLINE/OFFLINE dos módulos escravos
    - estado dos checks
    - texto visível dos dispositivos
  - Também desabilita controles offline.

- `sendCommand(url, input, body, previousState, devicePrefix)`
  - Envia o comando ao servidor via `fetch` usando `application/x-www-form-urlencoded`.
  - Em caso de erro:
    - reverte o estado visual
    - mostra mensagem de falha

- `toggleMaster(pin, input)`
  - Envia comando para `POST /api/master/toggle`
  - Parâmetros:
    - `pino`
    - `status`

- `toggleSlave(id, pin, input)`
  - Envia comando para `POST /api/slave/toggle`
  - Parâmetros:
    - `esp`
    - `pino`

Evento:
- `window.addEventListener('load', updateStatus);`
  - dispara a atualização assim que a página abre.

Resumo:
- Esse arquivo faz a sincronização do painel com o firmware do ESP32.
- Ele atualiza a tela, envia comandos e evita estados inconsistentes.

5) `include/web_style.h`

Esse arquivo define a aparência do painel.

Estrutura:
- `:root`:
  - define esquema de cores, fonte e background geral.
- `body`, `.page`, `.page-header`:
  - layout base.

Classes importantes:
- `.card`
  - box principal dos módulos.
- `.card-header`
  - área de título do módulo.
- `.badge`
  - etiqueta ONLINE/OFFLINE.
- `.device-list`
  - grid de dispositivos.
- `.device-row`
  - cada linha de item.
- `.switch`
  - estilo do toggle (interruptor).
- `.slider`
  - parte visual do switch.

Responsividade:
- `@media (max-width: 600px)`:
  - ajusta para celular
  - empilha os dispositivos em uma coluna
- `@media (prefers-reduced-motion: reduce)`:
  - reduz animação/transition para acessibilidade.

Acessibilidade:
- foco visível em `input:focus-visible`
- labels e `aria-live` para leitura por leitores de tela.

Resumo:
- Esse arquivo deixa a interface bonita, responsiva e acessível.

6) `src/main.cpp`

Este é o cérebro do firmware.

Funções principais e sua finalidade:

- `findDeviceIndex(uint8_t pin, const DeviceConfig *devices, size_t count)`
  - procura um GPIO dentro de uma lista de dispositivos.
  - retorna índice ou `-1` se não existir.

- `findSlaveIndex(int id)`
  - procura um módulo escravo pelo ID.
  - retorna índice da lista `SLAVE_MODULES`.

- `parseIntegerArgument(const char *name, int &value)`
  - lê um parâmetro da URL/formulário.
  - valida se é inteiro válido e não vazio.

- `isSlaveOnline(size_t index)`
  - verifica se módulo escravo ainda está ativo:
    - `slaveHasReported`
    - tempo desde a última comunicação menor que `connectionTimeoutMs`

- `appendJsonValue(...)`
  - adiciona pares no formato JSON.

- `buildStatusJson()`
  - monta o JSON com estado do mestre e dos escravos.
  - Produz campos como:
    - `m2`
    - `m4`
    - `c101`
    - `e101_p2`
  - Esse JSON alimenta o painel via `/api/status`.

- `sendError(...)`
  - envia resposta HTTP com status e texto.

- `requireAuthentication()`
  - verifica `WEB_AUTH_USERNAME` e `WEB_AUTH_PASSWORD`.
  - usa `server.authenticate(...)` para proteger as rotas.
  - se falhar, retorna 401/403 e pede autenticação.

- `handleRoot()`
  - serve a página HTML do painel (`GET /`)

- `handleStatus()`
  - responde `GET /api/status` com JSON de estado

- `handleStyle()`
  - serve `/style.css`

- `handleScript()`
  - serve `/app.js`

- `handleToggleMaster()`
  - recebe:
    - `pino`
    - `status`
  - valida o GPIO do mestre
  - altera saída digital com `digitalWrite(...)`

- `handleToggleSlave()`
  - recebe:
    - `esp`
    - `pino`
  - encaminha o comando ao módulo escravo via `POST`:
    - `http://IP_DO_ESCRAVO/toggle`, com `pino` no corpo
  - usa autenticação básica para propagar as credenciais

- `handleUpdateSlaveStatus()`
  - recebe os relatórios do escravo:
    - `esp`
    - `pino`
    - `status`
  - atualiza `slaveStates`, `slaveLastCommunication`, `slaveHasReported`
  - marca o módulo como online/offline conforme última comunicação

- `(...)`
  - lê sensores touch nos GPIOs 12 e 14
  - usa debounce de 50 ms
  - alterna as saídas GPIO 25 e 26, respectivamente, após toque confirmado
  - considera ativo o toque quando `touchRead()` fica abaixo do limite configurado

- `maintainWiFi()`
  - tenta reconectar quando o ESP perde a rede
  - evita reconexões em loop

- `setup()`
  - inicializa serial
  - configura GPIOs
  - reserva memória para estados dos módulos
  - conecta ao Wi‑Fi
  - registra todas as rotas web:
    - `/`
    - `/api/status`
    - `/style.css`
    - `/app.js`
    - `/api/master/toggle`
    - `/api/slave/toggle`
    - `/updateSlaveStatus`
    - `/api/slave/status`

- `loop()`
  - executa:
    - `server.handleClient();`
    - `maintainWiFi();`
    - leitura dos botões físicos

Resumo final da arquitetura:
- `include/config.h`: configuração da rede e autenticação.
- `include/devices.h`: lista dos dispositivos e módulos.
- `include/web_page.h`: HTML do painel.
- `include/web_script.h`: comportamento da interface e comunicação com o servidor.
- `include/web_style.h`: visual e responsividade.
- `src/main.cpp`: núcleo da aplicação, roteamento, GPIO, Wi‑Fi, autenticação e API.

Se quiser, eu posso fazer o próximo passo: inserir esses comentários diretamente no código, como blocos de comentário em cada função e em cada trecho relevante dos arquivos.