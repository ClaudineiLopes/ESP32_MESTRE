#pragma once

// Configuração de rede e autenticação do painel web do ESP32.
// Esses valores são definidos no arquivo de configuração e usados em setup()
// para conectar o mestre à rede Wi‑Fi e autenticar o acesso às rotas do painel.
#ifndef WIFI_SSID
// Define o SSID da rede Wi‑Fi do mestre. Altere para a sua rede.
#define WIFI_SSID "ONNET CLAUDINEI 2.4G"
#endif

#ifndef WIFI_PASSWORD
// Define a senha da rede Wi‑Fi do mestre. Altere para a sua senha.
#define WIFI_PASSWORD "84119012620"
#endif

#ifndef WIFI_IP_MESTRE
// Define o endereço IP fixo do mestre na rede local. Altere conforme necessário.
#define WIFI_IP_MESTRE 192, 168, 1, 100
#endif

#ifndef WIFI_GATEWAY
// Define o gateway da rede local. Altere conforme necessário.
#define WIFI_GATEWAY 192, 168, 1, 1
#endif

#ifndef WIFI_SUBNET
// Define a máscara de sub-rede da rede local. Altere conforme necessário.
#define WIFI_SUBNET 255, 255, 255, 0
#endif

#ifndef WEB_AUTH_USERNAME
// Define o nome de usuário para autenticação no painel web. Altere conforme necessário.
#define WEB_AUTH_USERNAME "Admin"
#endif

#ifndef WEB_AUTH_PASSWORD
// Define a senha para autenticação no painel web. Altere conforme necessário.
#define WEB_AUTH_PASSWORD "Admin"
#endif
