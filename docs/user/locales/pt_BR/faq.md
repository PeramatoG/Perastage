# FAQ

## O Perastage é um visualizador de DMX em tempo real?

Não. Não. Ele se concentra na edição de cena, revisão de MVR e documentação técnica. Veja o [Visão geral dos recursos](features.md).

## Qual é a diferença entre PSTG e MVR?

O PSTG preserva o contexto do projeto Perastage, layouts e símbolos do projeto para edição contínua. O MVR troca dados de cena com outras aplicações. Ver [Abrir arquivos MVR](opening-mvr-files.md).

## Quais plataformas de desktop são suportadas?

Windows, macOS e Linux. Ver [Instalação](installation.md) e os pacotes disponíveis para sua liberação.

## O Perastage pode importar e exportar MVR?

Sim, incluindo a abertura de um novo projeto ou a fusão no projeto atual. Ver [Abrir arquivos MVR](opening-mvr-files.md).

## O que é o Inspetor MVR / GDTF? É apenas leitura?

Ele navega em snapshots de projeto ou pacotes externos, definições, recursos e diagnósticos sem modificar o projeto ou arquivo. Ver [Inspetor](inspector.md).

## O Perastage pode baixar GDTFs?

Sim, através **Tools → Download GDTF**, com uma conta GDTF Share e acesso à rede. Ver [Download de GDTF](gdtf-download.md).

## Posso navegar no catálogo GDTF em cache offline?

Sim, se já existe um cache utilizável. O download ainda requer autenticação online. Ver [navegação em cache](gdtf-download.md#navegação-em-cache-e-offline).

## Os layouts e o PDF são suportados?

Sim. Sim. Componha páginas para impressão e exporte o layout selecionado com **File → Print Layout...**. Consulte [Layouts e PDF](layouts.md).

## Onde estão os logs? Como faço para relatar um problema útil?

Use **Help → Open Logs Folder** e **Help → Export Diagnostic Report...**. Inclua etapas de reprodução e revise arquivos antes de compartilhar. Ver [Solução de problemas](troubleshooting.md#registros-e-relatórios-de-diagnóstico).

## A automação externa está disponível?

A integração OSC e o MCP são integrações locais experimentais que requerem configuração separada. Veja o desenvolvedor [documentação de integração](https://github.com/PeramatoG/Perastage/blob/main/docs/developer/index.md) e [Adaptador MCP](https://github.com/PeramatoG/Perastage/blob/main/docs/developer/mcp_adapter.md). Para comandos incorporados do dia a dia, veja [Atalhos e barra de comandos](shortcuts-and-command-bar.md).

A versão independente inclui MCP. Ative o acesso nesta sessão em Preferências → Interface → Controle externo e copie a configuração. Teste `discover_capabilities` primeiro. Comandos ao vivo requerem Perastage on `127.0.0.1:49155` por padrão. Verifique a porta, o código de saída, os diagnósticos JSON e o controle sobre o fracasso. Depois de um tempo limite, verifique a cena antes de repetir uma edição. O alias da Microsoft Store é experimental. Se não puder copiar, verifique os aliases de execução nas configurações do Windows.

Os comandos offline da CLI funcionam mesmo com o acesso ao vivo desativado. Para usar o MCP, autorize um cliente de confiança para o projeto atual. Comece com acesso somente para leitura e conceda separadamente as permissões de edição e de acesso ao catálogo.

## Como faço para trocar arquivos MVR em uma rede local?

Em uma rede confiável, aberto **File → MVR-xchange...** nas duas estações. Escolha a interface conectada à mesma rede e use o mesmo grupo. Clique **Start**, então **Discover Now**. Publicar em uma estação e solicitar o arquivo anunciado no outro. A preparação da exportação pode pausar brevemente a interface. **Stop** ou fechar a caixa de diálogo cancela transferências pendentes. Verifique o log e o firewall, reinicie e solicite novamente, se necessário.
