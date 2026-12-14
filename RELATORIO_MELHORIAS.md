# Relatório de análise — ESP32_MESTRE

**Data:** 14/12/2026  
**Escopo:** firmware mestre, configuração, API HTTP, painel web e documentação.  
**Método:** leitura estática dos arquivos versionados e compilação PlatformIO do ambiente `esp32dev`. Não foram realizados testes em hardware, análise de tráfego ou validação dos módulos escravos.

## Resumo executivo

A aplicação tem uma estrutura simples e funcional: o ESP32 mestre hospeda o painel, valida os comandos recebidos, encaminha operações aos escravos e expõe estados para a interface. O firmware compilou com sucesso.

Foram encontrados dois itens prioritários: credenciais reais/inseguras definidas em arquivo versionado e GPIOs acionados pelos sensores touch sem configuração explícita como saída. Também há problemas de marcação HTML gerada, dependências externas no painel e documentação que não acompanha por completo a implementação atual.

### Estado após a implementação

- GPIOs 25/26 são inicializados como saídas; o firmware avisa sobre o strap de GPIO 12. A validação elétrica e os testes de boot ainda dependem do hardware.
- O HTML dos cartões foi corrigido, o controle de pulso recebeu ID único e há teste nativo para dois módulos.
- Recursos de CDN não utilizados foram removidos; validações de pinos, IDs/IPs e modos de dispositivo foram adicionadas.
- Chamadas remotas verificam o estado do Wi-Fi e usam timeouts menores, mas continuam síncronas no loop do servidor.
- README/diagrama, testes nativos, workflow de CI e fixação da plataforma foram atualizados.
- A rotação/remoção das credenciais versionadas identificadas na análise permanece pendente.

## Achados priorizados

### Alta — credenciais embutidas e versionadas

Em [include/config.h](include/config.h), as credenciais de Wi-Fi e de autenticação HTTP têm valores concretos por padrão. A senha de autenticação web é fraca e não exige substituição: a validação só rejeita valores vazios. Como o arquivo está versionado, os valores podem permanecer acessíveis no histórico mesmo após uma alteração futura.

**Recomendado:**

1. Trocar imediatamente as credenciais atualmente configuradas, incluindo a senha Wi-Fi, e não reutilizar senhas.
2. Remover segredos do arquivo versionado; manter um arquivo local ignorado pelo Git e disponibilizar um exemplo sem valores reais.
3. Garantir que a compilação falhe ou que o firmware recuse iniciar o servidor quando ainda houver credenciais de exemplo/padrão.
4. Se o repositório ou o histórico já foi compartilhado, tratar os valores como expostos. A rotação continua necessária mesmo que o histórico seja posteriormente reescrito.
5. Não expor o servidor HTTP diretamente à internet. HTTP Basic sobre HTTP não protege as credenciais nem os comandos contra observação na rede; preferir VPN ou uma camada HTTPS confiável.

### Alta — GPIOs 25 e 26 não são inicializados como saídas

Em [src/main.cpp](src/main.cpp), `processButton()` alterna os GPIOs 25 e 26, mas `setup()` configura como `OUTPUT` apenas os pinos listados em `MASTER_DEVICES` (atualmente outros GPIOs). Sem configurar esses dois pinos como saída, o acionamento físico pode não produzir o nível elétrico esperado.

**Recomendado:** configurar explicitamente as saídas 25 e 26 durante a inicialização, ou incluí-las no modelo de dispositivos se também devam ser controláveis/visíveis pelo painel. Confirmar o comportamento com o hardware real e documentar se são saídas exclusivas dos sensores touch.

### Média — marcação HTML inválida e identificador vazio no controle de pulso

Em [include/web_page.h](include/web_page.h), o cartão dos escravos abre um `<h2>` e fecha elementos incompatíveis (`</p>`), deixando a estrutura do cabeçalho inválida. Além disso, o botão de pulso é gerado com `id=""`, que não identifica unicamente o controle e pode causar problemas para scripts, acessibilidade e testes.

**Recomendado:** gerar corretamente os elementos do cabeçalho, usar o nome/cômodo definido na configuração do módulo e atribuir ao botão um ID único (ou remover o atributo se não for necessário). Validar o HTML gerado com um validador e testar cartões com mais de um módulo.

### Média — painel depende de recursos hospedados externamente

Embora HTML, CSS e JavaScript próprios sejam servidos localmente, [include/web_page.h](include/web_page.h) carrega favicon, Bootstrap Icons, CSS e JavaScript do jsDelivr/Flaticon. Isso faz parte da interface depender de acesso à internet e adiciona dependência de terceiros; os estilos/scripts externos também aumentam a superfície de cadeia de fornecimento. O JavaScript do Bootstrap aparenta não ser necessário para os controles implementados.

**Recomendado:** remover dependências não utilizadas e, para operação local/offline, servir os recursos necessários localmente. Se algum recurso externo permanecer, fixar versões e usar mecanismos de integridade apropriados quando suportados.

### Média — encaminhamento síncrono pode bloquear o servidor

Em [src/main.cpp](src/main.cpp), o encaminhamento HTTP ao escravo é síncrono e pode aguardar até os timeouts de conexão e resposta. Como o `WebServer` é atendido no loop principal, uma falha ou lentidão do escravo pode atrasar outros pedidos, a atualização do painel e a leitura dos sensores touch.

**Recomendado:** medir o comportamento com escravo indisponível e sob várias consultas simultâneas. Manter timeouts curtos e explícitos; se a latência observada for significativa, separar o encaminhamento do atendimento HTTP por fila/tarefa ou adotar comunicação assíncrona adequada ao ambiente.

### Média — configuração de módulos não é validada completamente

Os IDs e GPIOs dos módulos são configurados manualmente em [include/devices.h](include/devices.h). A documentação afirma que o ID deve coincidir com o último octeto do IP, mas não há validação dessa regra no firmware. IDs ou GPIOs duplicados também podem produzir chaves de status e controles ambíguos.

**Recomendado:** validar no início do `setup()` (ou em ferramenta de configuração/compilação) unicidade de IDs, unicidade de GPIOs por módulo e as regras de IP documentadas; emitir erro claro no Serial e evitar iniciar com configuração inválida.

### Média — documentação não reflete todos os recursos e detalhes atuais

O [README.md](README.md) descreve as rotas de toggle e status, mas não documenta `POST /api/slave/pulse`. O [DIAGRAMA_BLOCOS.md](DIAGRAMA_BLOCOS.md) também não representa o fluxo de pulso. A página HTML usa nomes fixos para cartões de escravos, em vez de refletir integralmente os dados de configuração.

**Recomendado:** atualizar README e diagrama com o endpoint de pulso, parâmetros, duração permitida, confirmação/resposta do escravo e comportamento de estado. Manter os exemplos alinhados com `DeviceConfig` e indicar claramente quais estados vêm do escravo.

### Baixa — GPIO 12 é pino de configuração de boot em placas ESP32 clássicas

O touch local utiliza GPIO 12, que em módulos ESP32 clássicos também participa da seleção de tensão da memória flash durante o boot. O efeito depende da placa e do circuito conectado, mas uma condição elétrica inadequada nesse pino pode impedir a inicialização.

**Recomendado:** conferir o datasheet/esquema da placa e validar ciclos de reinicialização com o circuito final conectado. Se houver risco de strap, escolher um GPIO touch alternativo compatível com a variante do ESP32 utilizada.

### Baixa — ausência de testes automatizados e versões reproduzíveis

Não foram encontrados testes automatizados no projeto. O arquivo [platformio.ini](platformio.ini) identifica placa e framework, mas não fixa a versão da plataforma. Isso dificulta detectar regressões e reproduzir builds após atualizações do ecossistema.

**Recomendado:** adicionar testes focados para validação de parâmetros, mapeamento de módulos e geração da resposta de status; adicionar uma compilação PlatformIO automatizada. Fixar versões de plataforma/dependências após validar a combinação usada em produção.

## Boas práticas já presentes

- As rotas de controle e consulta exigem autenticação.
- Os parâmetros de GPIO, estado e módulo são validados antes do acionamento/encaminhamento.
- As requisições ao escravo têm timeout definido e falhas são convertidas em erro HTTP, com registro no Serial.
- O painel reverte o estado visual quando um comando falha e desabilita controles de módulos offline.
- Os dados configuráveis exibidos como texto passam por escape HTML.
- A interface inclui foco visível, rótulos acessíveis, layout responsivo e suporte a movimento reduzido.
- O README documenta a limitação de HTTP Basic sem TLS e recomenda VPN ou HTTPS para acesso externo.

## Plano sugerido

1. **Imediato:** trocar credenciais expostas/fracas e impedir o uso de valores padrão; confirmar a exposição do histórico do repositório.
2. **Próxima correção de firmware:** inicializar os GPIOs 25/26 e validar o circuito/pino touch GPIO 12.
3. **Próxima correção da interface:** corrigir o HTML do cartão, remover o ID vazio e testar a página com múltiplos módulos.
4. **Robustez e manutenção:** reduzir dependências remotas, validar configurações e limitar o impacto de chamadas lentas aos escravos.
5. **Qualidade contínua:** sincronizar documentação, adicionar testes/compilação automatizada e fixar versões após validação.

## Verificação executada

`pio run -e esp32dev` — **sucesso** após as alterações. `pio test -e native` não pôde ser executado neste Windows porque não há compilador nativo `gcc`/`g++`; o workflow de CI executa os testes em Linux. A compilação não valida comportamento elétrico, segurança do transporte HTTP nem interoperabilidade com firmware dos escravos.
