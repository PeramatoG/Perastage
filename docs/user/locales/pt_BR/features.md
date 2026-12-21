# Visão geral dos recursos

Perastage é uma ferramenta de desktop de código aberto para iluminação e aparelhamento de trabalho de cena e documentação técnica.

## Fluxos de trabalho do projeto MVR

[Abrir, fundir e exportar MVR](opening-mvr-files.md), rever conflitos e salvar o trabalho em curso como projetos PSTG.

## GDTF e GDTF Share

Use definições de refletor e dicionários locais, [busca/baixamento de GDTFs](gdtf-download.md), navegue em cache de dados de catálogo offline e revise revisões e modos DMX. O Editor de Refletores inspeciona Modelos e preserva recursos GDTF de autoria.

## MVR / GDTF Inspector

[Inspecionar](inspector.md) snapshots de projeto e pacotes externos sem editá-los. Navegue por árvores de cena/pacote, definições de refletor, XML, visualizações e problemas relatados.

## Visualização 2D e 3D

[Planos de revisão e relações espaciais](views.md), escolha estilos de renderização e use controles de movimento, eixo e encaixe. Ajuste o detalhe do modelo para cenas maiores.

## Edição de cena, tabelas, patch e agrupamento

Editar luminárias, treliças, suportes e objetos; revisar metadados e patch; organizar camadas e grupos. Use edições de tabela, colocação contínua, Undo/Refazer e o incorporado [Console](shortcuts-and-command-bar.md).

## Criar a partir de texto

[Gerar cenas iniciais](create-from-text.md) de texto colado, TXT ou pilotos de PDF, revise correspondências do tipo luminária, escolha modos ou continue com o retorno genérico.

## Layouts e documentação em PDF

[Organizar páginas para impressão](layouts.md) com visualizações 2D, legendas, tabelas de eventos, texto e imagens. Compartilhar modelos e exportar PDFs de layout.

## Integração local experimental

OSC e [MCP](https://github.com/PeramatoG/Perastage/blob/main/docs/developer/mcp_adapter.md) oferecer integração local experimental para automação configurada separadamente. Contratos técnicos pertencem ao [documentação do desenvolvedor](https://github.com/PeramatoG/Perastage/blob/main/docs/developer/index.md).

## Plataformas e fonte

O Perastage suporta Windows, macOS e Linux e está licenciado sob GNU GPL versão 3 ou posterior. Ver [Instalação](installation.md) para pacotes de liberação e o [repositório](https://github.com/PeramatoG/Perastage) para informações de fonte e contribuição.

## Patch DMX manual

O patching manual de um dispositivo preserva um início válido do Universo / Canal (canal 1-512), mesmo quando sua pegada principal do GDTF excede esse universo. Um celular vermelho do Canal explica o transbordamento, pegadas não resolvidas ou sobreposições no pairar. Por exemplo, 180 canais a 1.400 abrangeriam 1.400–1.512 e 2,1–2,67 sob roteamento contínuo de Auto Span hipotético. Isso é informativo: o MVR padrão armazena o início, não garante esse roteamento e o aplicativo de recebimento / controlador deve suportá-lo. As pausas secundárias do DMX permanecem inalteradas. O AutoPatch e o patch sequencial multi-fixture intencional mantêm seu comportamento de embrulho de universo existente.

## Visualizador de patch DMX

Abra **View → DMX Patch** para inspecionar os 512 canais de qualquer universo abaixo da viewport 2D/3D ativa. As células compactas e a contagem de colunas se adaptam automaticamente à largura disponível; insira um número de universo para inspecionar um universo vazio. As cores seguem as cores da apresentação do refletor, os rótulos mostram atributos físicos do canal GDTF e o texto passa o mouse identifica todos os ocupantes e quebra. Células listradas indicam sobreposições. A lista de diagnóstico explica definições, atribuições e transbordamento ausentes; canais além de 512 não são continuados em outro universo. A grade é aberta em modo de inspeção. Feche-o para recuperar o espaço da vista; visibilidade e altura são lembradas. Está temporariamente escondido nos modos Layout e Inspector. Use os controles de legenda para fechar ou maximizar o painel. O ícone de aviso abre uma lista de diagnóstico rolável em vez de uma longa dica de ferramenta.

Cada nome de refletor aparece apenas em sua primeira linha; números de canal centralizados, um primeiro canal encaixotado e cantos de início / extremidade arredondados identificam sua extensão. **Declared offsets** é habilitado por padrão para definições ambíguas para inspecionar bytes explicitamente provisórios em relação ao início primário: fronteiras tracejadas e pontos de interrogação distingui-los, e a contagem provisória é separada da ocupação confirmada e conflitos. Esta opção não repara quebras, reescreve arquivos ou se estende para outro universo. Os contornos de seleção e pairar permanecem sincronizados com a tabela de refletor e os visualizadores, usando a seleção de cyan da tabela e as cores do hover verde sem alterar as cores de preenchimento do refletor. Nomes de refletores são ousados. Clique em um canal para selecionar seu(s) dispositivo(s) na tabela e em ambos os visualizadores; Ctrl-click adiciona e Shift-click alterna. Um clique simples em um canal gratuito limpa a seleção. Aplicam-se preferências de promoção de grupo; os canais sobrepostos selecionam todos os refletores de ocupação. A seleção nunca altera endereços DMX. Movendo o ponteiro sobre um canal de patch ou linha de tabela de refletor destaca o mesmo refletor no patch, tabela e visualizadores; deixar limpa o pairar enquanto a seleção permanece ciano.

### Atribua endereços primários arrastando

Ative **Patch** na barra de ferramentas de cena e escolher o universo de destino. Arraste um refletor da janela de visualização 2D ou 3D, da tabela Fixtures ou de uma célula de grade ocupada. Arrastar um dispositivo selecionado mantém a seleção. Mesmo uma célula secundária move apenas a atribuição primária. Interrupções secundárias e mapeamentos de rede permanecem no lugar.

Os refletores seguem a ordem de seleção. Grupos explícitos se expandem em ordem infantil e duplicatas contam uma vez. A cronologia desaparecida volta à ordem UUID. Cada refletor reserva-se o seu vão primário completo, incluindo lacunas. O primeiro deve caber no endereço de entrega exato. Os refletores subsequentes podem começar no canal 1 do próximo universo. Verifique o alcance no emblema antes de liberar. Segure perto de uma borda vertical para rolar.

A cor âmbar indica o primeiro canal compartilhado. Solte o botão do mouse para manter os dois refletores nesse canal. O vermelho impede a operação, por exemplo, se houver ocupação incerta, um refletor bloqueado ou um modo não resolvido. Pressione Esc ou solte fora da grade para cancelar. **Undo** desfaz todo o lote. Desative **Patch** para voltar a arrastar objetos na cena com a grade aberta. Fechar a grade ou sair da cena desativa a ferramenta.
