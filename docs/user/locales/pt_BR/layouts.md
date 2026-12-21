# Layouts e PDF

Os layouts organizam visualizações de cena e informações de suporte em páginas para impressão.

## Espaço de trabalho do modo Layout

Escolha **View → Layout Views → Layout Mode View**. O **Layouts** lista está à esquerda, a folha editável está no centro, e **Properties** está à direita. Os ícones abaixo da lista adicionam, renomeiam, excluem, importam e exportam páginas. Os mesmos comandos estão disponíveis no menu de contexto de uma página.

Alternar **Snap to grid** na barra de ferramentas Layout para alinhar quadros arrastados e redimensionar alças para a grade da página. Clique em papel vazio e no conjunto **Grid spacing** sob **Properties → Page setup**. Cada página salva seu próprio espaçamento, de 0,5 a 50 mm (padrão 2 mm). O modo imperial mostra polegadas. O zoom não altera o espaçamento. Para um grupo, o primeiro elemento selecionado ancora o movimento e os outros mantêm suas posições relativas. A grade começa e não é impressa.

Use **View → Properties** para mostrar ou esconder o painel. Arraste sua legenda para flutuar ou acopará-la e arraste o divisor para redimensioná-lo. O espaço de trabalho Layout lembra sua atracação e visibilidade entre as visitas. Para restaurar o encaixe padrão, escolha **Layout Mode View** novamente enquanto já estiver no Modo de Layout.

Clique em espaço de folha vazia para ver o nome da página, tamanho do papel A3/A4, orientação e dimensões. Selecione um elemento para editar seu quadro e ver sua ordem de empilhamento e configurações específicas do tipo. Propriedades seguem a preferência de unidade de distância. As dimensões e quadros de papel usam milímetros em Métrica e polegadas no Imperial, com uma e três casas decimais, respectivamente. O centro da vista utiliza metros ou pés. Use as setas de passo para ajustar números ou digite um valor diretamente. Enter aplica um número digitado ou nome, e Escape descarta a entrada pendente. As dimensões da imagem mantêm a proporção da imagem e os quadros da porta de visualização mantêm sua precisão de ponto fracionado.

Cada elemento mostra **Transform**, **Stacking order**, então **Appearance**. Em **Stacking order**, use as setas para mover uma posição em direção à frente ou para trás, ou use os ícones para se mover diretamente para qualquer extremidade. A aparência controla o contorno, sua cor e sua largura em pontos de documento. Caixas de texto, legendas e tabelas de eventos também suportam uma cor sólida ou fundo transparente. Passe o mouse sobre um ícone para o seu nome de ação. Caixas de texto, legendas e tabelas de eventos usam o mesmo selecionador de fontes que o Editor de etiquetas de refletor. Para editar etiquetas de refletor enquanto enquadra uma visualização, abra o **2D View Editor**.

Quando vários elementos são selecionados, o painel mostra valores de quadro comuns e marca valores diferentes **Mixed**. Use o existente **Alignment** barra de ferramentas para editar a seleção em conjunto.

Para uma caixa de texto, o painel mostra seu conteúdo e permite editar a tipografia uniforme para toda a caixa. Uso **Edit Text…** para edições de conteúdo, formatação de execução individual ou trabalho com formatação mista ou legada. O fundo e o contorno podem ser alterados de forma independente. Cada mudança aceita pode ser desfeita.

## Preparar uma página

1. Abra **View → Layout Views → Layout Mode View**. Mostrar o **Layouts** painel de **View** se necessário.
2. Selecione um layout ou use **Add** para criar um. **Rename** e **Delete** gerenciar páginas; o último layout não pode ser excluído.
3. Use o menu de contexto do layout para escolher o tamanho e a orientação do papel A3/A4. A mudança de papel mantém as posições do elemento, os tamanhos do quadro e as escalas de desenho inalteradas.
4. Adicionar elementos da barra de ferramentas de layout:

| Ação | Conteúdo |
| --- | --- |
| **Add 2D View** | Uma visão de cena 2D |
| **Add Legend** | Uma legenda dos refletores |
| **Add Event Table** | Informações sobre o evento |
| **Add Text** | Notas e títulos |
| **Add Image** | Imagens como logotipos |

Edite as configurações disponíveis de cada elemento para escolher o conteúdo e a apresentação. Verifique dados de cena no [vistas e tabelas](views.md) antes de produzir documentação.

Edite uma legenda para reordenar ou ocultar tipos, defina nomes personalizados, escolha símbolos de Inúmera/Frente/Lado e mostre ou oculte a coluna do canal. Os símbolos laterais habilitados estão incluídos no PDF vetorial quando um símbolo correspondente está disponível. Símbolos de grandes dimensões são cortados em sua coluna e linha; quadros muito pequenos podem ocultar linhas.

## Organizar e editar

Clique em um quadro para selecioná-lo. **Ctrl + click** alterna um elemento e **Shift + click** acrescenta um. **Shift + drag** no espaço de página vazio adiciona cada quadro de interseção; adições de marquise seguem a ordem de empilhamento de volta para frente, com laços ordenados por 2D View, Legend, Event Table, Text, Image e, em seguida, sua ordem armazenada. Quadros sobrepostos são escolhidos na frente. A mais nova seleção restante é a principal (esboço mais escuro). Remover e selecionar um elemento novamente faz com que seja o mais novo. Clique em espaço vazio para limpar a seleção; um espaço vazio comum arrastar ainda pans. A seleção é independente da seleção de cena e limpa ao alternar páginas.

Arraste qualquer quadro selecionado para mover toda a seleção. Posições relativas e tamanhos de quadro permanecem inalterados. Um único quadro ainda tem alças de redimensionamento; uma seleção múltipla tem contornos e um limite coletivo, sem alças de redimensionamento. Clique duas vezes em um quadro específico para editar apenas esse elemento. Clique com o botão direito do mouse em um único quadro para controles de edição, exclusão e empilhamento; uma seleção múltipla oferece exclusão em lote. **Delete** remove todos os elementos selecionados em uma etapa de Desfazer. Use a roda para ampliar e **Z** para encaixar o layout.

O compartilhado **Alignment** barra de ferramentas funciona em seleções de layout misto de dois ou mais elementos. Escolha **Extents**, **First selected**, ou **Last selected**, então **Align Top**, **Align Bottom**, **Align Left**, **Align Right**, **Center Horizontally**, ou **Center Vertically**. Primeira e Última seguir a cronologia de seleção e manter esse quadro de referência estacionário. Os limites geométricos usam quadros de página completos; pontos de inserção significam as origens da página superior esquerdo, nunca pontos de inserção de refletor dentro de uma viewport. Os botões do plano de trabalho são desativados no modo de layout.

Viewports mantém a precisão do ponto fracionado. Outros elementos usam pontos inteiros: o alinhamento redonda suas posições-alvo para o ponto mais próximo (laços de meio ponto em direção ao infinito positivo), com no máximo 0,5 pt erro por eixo. Um arrasto de grupo misto reúne seu delta comum para pontos inteiros, de modo que todas as posições relativas permanecem exatas. Extensão alinhamento de seleções contendo quadros inteiros pára dentro de 0,5 pt, evitando deriva em cliques repetidos. O alinhamento puro do viewport mantém a precisão fracionada. O alinhamento e o movimento da página preservam escalas de viewport, câmeras, filtros e posições de cena; decorações de seleção nunca imprimem.

Página Adicionar, renomear, excluir, orientação e modelo Importar compartilhar o histórico de desfazer/refazer do projeto com edição de elementos. Cliques de seleção e edições inalteradas não adicionam histórico. Um movimento concluído ou redimensionar registra uma mudança; **Escape** ou a perda da captura do mouse cancela a visualização sem alterar o documento salvo.

Salvar o `.pstg` projeto para manter seus layouts. **Export template** cria um portátil `.pslayout` pacote incluindo imagens referenciadas. **Import template** aceita `.pslayout` e legado `.json` templates.

## Escala Viewport e propriedades numéricas do quadro

Clique duas vezes em uma visualização 2D e escolha **Viewport properties**. Largura do quadro e altura usar milímetros. Mova o elemento na página Layout para mudar sua posição. Milímetros exibidos sem casas decimais. Você pode inserir valores fracionários; campos inalterados mantêm sua precisão armazenada completa em projetos e modelos. Os botões de seta ajustam as dimensões do quadro por 1 mm, os centros mundiais em 0,01 m e o denominador de escala por 1. Eles retêm valores fracionários internamente; digitando valores personalizados e escolhendo uma escala comum permanecem disponíveis. Quadros podem estar parcialmente fora da página; apenas a parte dentro da página é impressa. As dimensões do quadro devem ser de pelo menos 1 ponto (cerca de 0,353 mm), com posições e dimensões delimitadas a 200000 pontos.

**Free / Variable** é o padrão para novas visualizações, projetos antigos e modelos. Use o editor visual existente para ampliar, fazer panorâmica e encaixar a cena. O redimensionamento mantém o fluxo de trabalho flexível estabelecido. A escala livre efetiva aproximada, quando disponível, descreve a câmera armazenada e o quadro atual; não é um bloqueio. O editor **Visual framing** controle deslizante ajusta o enquadramento visual, não uma proporção física.

Escolha **Fixed** explicitamente para uma escala de desenho exata. Os modos de comutação mantêm o centro de visualização atual em ambas as direções. As edições de centro de panorâmica ou numérica no modo fixo permanecem no lugar quando o bloqueio de escala é liberado. Selecione 1:25, 1:50, 1:100, 1:200 ou 1:500, ou insira um denominador personalizado entre 0,01 e 1000000. Às 1:50, um medidor de cena ocupa 20 mm no papel; em 1:100 ocupa 10 mm. O centro armazenado usa medidores de cena: Top X/Y, Frente X/Z, Lado Y/Z. A exibição horizontal do lado corre em direção ao Y negativo; o centro numérico permanece mundial Y. Altere o centro numericamente ou pan diretamente no editor visual. No modo fixo, o retângulo vermelho mostra a cultura real na escala selecionada. Um aviso visível identifica a relação fixa e explica por que o zoom é bloqueado. Zoom, ajuste e o controle deslizante de enquadramento Visual são bloqueados; arrastando e as teclas de seta movem o centro sem alterar a escala. Redimensionar o editor se encaixa no retângulo exibido na janela, preservando a área mundial dentro dela. A mudança de volta para o modo livre restaura o zoom livre anterior, mantendo o centro de visualização mais recente. Ambos os modos usam o renderizador de cena 2D comum para a visualização de layout, preservando o mesmo desenho de cena e símbolos.

A escala fixa preserva o tamanho e o centro do objeto ao mover ou redimensionar o quadro; um quadro maior revela mais cena. Zoom do editor de layout, resolução de exibição de DPI e resolução de captura afetam a rasterização da tela, independentemente da geometria do papel. Mudar de volta para **Free / Variable** para usar o zoom livre preservado no mais recente centro. Filtros, rótulos e configurações de apresentação são mantidos. Alterações válidas em **Viewport properties** pré-visualização imediatamente no editor, incluindo modo de escala, escala de desenho, centro e tamanho do quadro. Números incompletos ou inválidos mantêm a última visualização válida. **Cancel** (ou fechar a caixa de diálogo de propriedades) restaura as propriedades e o enquadramento anteriores; **OK** mantém as mudanças no projeto do editor. As edições de propriedades são rascunhos até o editor externo **OK**; **Cancel** descarta-os. As alterações aceitas participam da persistência de Undo/Redo e PSTG/PSLAYOUT.

## Exportar PDF

Selecione um layout não vazio e escolha **File → Print Layout...**. Escolha um gravível `.pdf` destino. O PDF usa o tamanho e a orientação da página do layout selecionado e inclui seus elementos suportados. Reveja o arquivo exportado antes de imprimir ou compartilhar.

Para visualizações ausentes, erros de saída incorretos ou exportação, consulte [Solução de problemas](troubleshooting.md#problemas-de-layout-e-pdf).

Os rótulos de refletor usam o rosto selecionado no Editor de etiquetas de refletor e em viewports 2D e Layout. PDF usa a mesma face quando pode incorporá-lo. Os padrões de projeto e o fixture sobrepõem as viewports do Layout de feed. Ver [Etiquetas dos refletores](views.md#etiquetas-dos-refletores) para âmbito e unidades.

Use **Font family** ao editar uma legenda ou Tabela de Eventos. A seleção se aplica a esse elemento e preserva seus papéis regulares e ousados. Para o texto livre, selecione um vão para aplicar uma família a esse vão ou deixe a seleção vazia para aplicá-la a todo o elemento. Cada elemento de texto pode usar fontes diferentes. Perastage, Noto Serif e Source Sans 3 têm rostos itálicos genuínos e ousados. Noto Sans Mono tem Regular e Bold. Uso **Document preview** no editor de texto para ver a renderização de layout compartilhada. O controle de edição nativo pode exibir uma renderização de sistema diferente enquanto você edita.

O texto livre usa o mesmo pesquisável **Font family** picker como etiquetas de refletor. **Size (pt)** define o tamanho em pontos de documento. **Color** aplica-se ao texto selecionado, ou à caixa inteira quando não há seleção. Caixas de texto legadas começam em preto. A edição de uma caixa de legado mantém uma cópia de recuperação de seu rich text original. O layout e o PDF usam as cores que você escolher no Editar texto.

### Visualização da tabela de eventos e PDF

Layout e PDF usam os mesmos avanços e linhas de base de fonte. A escala de papel de zoom e saída transforma a composição. As legendas envolvem nomes de grupos dentro de suas colunas. As células da tabela de eventos exibem uma linha e usam uma elipse para o transbordamento quando ela se encaixa. A fonte completa permanece editável em ambos os casos.

### Fontes instaladas e portabilidade

O selecionador de fontes agrupa nomes de família simples sob **Included with Perastage** e **Installed on this computer**. Digite em **Search fonts** para filtrar qualquer grupo. Passe o mouse sobre uma fonte ou use as teclas de seta para visualizá-la no Editor de etiquetas de refletor ou no exemplo pop-up do Editor de texto de layout. Clique em uma família ou pressione **Enter** para o escolher. Imprensa **Escape** ou clique fora da lista para descartar a visualização. O editor **Apply**, **OK**, e **Cancel** ações ainda controlam a edição pendente.

A dica de ferramenta da fonte selecionada descreve sua fonte, disponibilidade e capacidade de PDF. Fontes incluídas mantêm a aparência do documento portátil entre computadores. As etiquetas de refletor oferecem Bold e Italic. Se o estilo solicitado estiver faltando, o Perastage usa um rosto compatível real e relata a substituição.

Os projetos armazenam a seleção e a mantêm quando uma fonte está faltando. Eles não carregam arquivos de fonte instalados. Uso **Refresh fonts** em um editor de fontes após a instalação ou remoção de uma fonte, ou selecione uma família diferente. A mesma seleção salva pode se recuperar depois que o rosto correspondente estiver disponível.

O Perastage pode renderizá-las de fontes TrueType e OpenType/CFF estáticas compatíveis localmente, incluindo rostos individuais de coleções suportadas. O PDF pode incorporar um rosto TrueType autônomo suportado quando seus metadados o permitirem. Ele usa um fallback aprovado para rostos restritos, de visualização e impressão, apenas para bitmap ou não suportados e relata as substituições após a exportação. Diferentes avanços de fallback podem mudar as quebras de linha. Os metadados de fonte não podem confirmar todos os termos de licença. Verifique a licença para o uso e distribuição pretendidos.

O pacote de retorno cobre acentos espanhóis, grego, cirílico e texto comum em árabe e hebraico. PDF preserva texto em forma suportado para seleção e pesquisa. Glifos ausentes são relatados nos detalhes da exportação.

### Tamanho do papel de saída

Páginas que contêm um viewport fixo exigem **100% document-size output**: selecione o mesmo tamanho de papel que o Layout. Um tamanho de papel de saída diferente é rejeitado com uma explicação, antes de escrever um PDF. Para usar um tamanho de papel diferente, altere o papel Layout primeiro; escalas fixas existentes e geometria do elemento permanecem inalteradas, enquanto o limite da página muda. Imprima o PDF em **Actual size / 100%** no driver da impressora; O Perastage não pode controlar a escala subsequente do driver.

Para páginas contendo apenas viewports em escala livre, a impressão em PDF encaixa uniformemente a página de layout original completa no papel de saída, ancorado na parte superior esquerda, com espaço não utilizado na direita ou na parte inferior. Visualizações 2D, Legendas, Tabelas de Eventos, texto livre e imagens preservam suas posições relativas, proporções, sobreposição e clipes. A mudança de papel não recaibe a câmera 2D nem altera sua cultura visível. O conteúdo fora da página original permanece recortado. A impressão mantém a orientação do documento e não edita o layout ou marca o projeto sujo.

As imagens mantêm seus quadros de documentos; a resolução do raster de impressão segue o tamanho final no alvo de 300 DPI existente, sujeito a limites de pixel. Alfa continua a achatar para branco. O texto livre mantém sua formatação existente e a tipografia de PDF; esta correção de mapeamento de página não estabelece a paridade de visualização de texto livre / tipografia PDF.

Escala física garante colocação de geometria de cena, não paridade de tipografia para todos os recursos de apresentação existentes. As limitações existentes de texto em papel-espaço, esboço e estilo de símbolo permanecem; anotações e amplas alterações de tipografia pertencem a marcos posteriores.

## Estilos reutilizáveis de etiquetas de refletores

Clique com o botão direito do mouse em um quadro de viewport 2D e escolha **Fixture label settings...**. Selecione **Inherit project presentation** ou um estilo de projeto nomeado. **Create style from current settings...** captura configurações de campo reutilizáveis; estilos nomeados podem ser editados, renomeados ou duplicados. Criar um estilo move campos de viewport compartilhados para o perfil; ajustes fixture-local permanecem locais. A caixa de diálogo indica ajustes locais ativos. A edição de um estilo nomeado atualiza todas as portas de visualização usando-a, incluindo outras páginas. Estilos referenciados não podem ser excluídos; restaurar herança em suas visualizações de referência primeiro.

**Customize current viewport...** abre o Editor de Etiquetas Fixture existente com explícito **Current Layout viewport** e **Selected fixtures in current Layout viewport** escopos. No **2D View Editor**, clique em um refletor para selecionar seus rótulos; Shift-click adiciona ou remove um refletor. Os equipamentos selecionados são delineados, e **Edit Fixture Labels...** abre seu escopo local. O arrastamento ainda prende a câmera e não pode mover luminárias de cena. Esta seleção não altera a seleção do projeto nem cria entradas do Undo. Para o fluxo de trabalho do menu de contexto do quadro, selecione refletores na cena comum antes de abrir as configurações do rótulo. A mesma visualização, seletor de fundo e arrastamento de campo permanecem disponíveis. Somente a orientação e o campo editados se tornam explícitos. A visibilidade, fonte, tinta, contorno, âncora, alinhamento e deslocamentos de cada campo herdam como uma unidade; alterar um campo copia suas propriedades atuais nesse escopo. **Reset to Default** neste editor limpa apenas as configurações locais desse escopo. **Restore inherited settings** na caixa de diálogo viewport limpa sua atribuição de perfil e todos os ajustes locais. Nenhuma operação remove as substituições de equipamentos do projeto.

Precedência, primeiro mais alto: campo de visualização local viewport, campo de viewport personalizado, campo de perfil nomeado, substituição de luminária de projeto, campo padrão do projeto, configuração legada. Campos perdidos herdam. Um campo local permanece independente das edições de perfil posteriores até a redefinição. Os perfis cobrem Nome do refletor, ID do refletor e endereço DMX para a parte superior, frontal e lateral. Bottom mantém seu mapeamento histórico de chave de estilo Side e colocação de Top-plane; não é uma orientação padrão adicional GDTF SVG.

O editor aninhado **Apply** mantém o rascunho de pré-visualização; **OK** aceita-o na caixa de diálogo exterior. O exterior **OK** publica uma operação Undo; **Cancel** descarta todas as suas mudanças. Abrir configurações, selecionar um estilo ou alterar o fundo de visualização não salva ou sujar o projeto. As edições de câmera/escala usam o mesmo escopo de rótulo local quando abertas no editor de câmera de layout.

Perfis e ajustes locais são metadados de apresentação do projeto no PSTG. Os arquivos PSLAYOUT portáteis incluem definições de perfil referenciadas. As importações reutilizam um ID/definição idêntico ou remapeiam deterministicamente um ID conflitante. Os perfis ausentes rejeitam a operação com diagnósticos em vez de mudar silenciosamente a aparência. Os dados da cena MVR e os arquivos externos do GDTF permanecem inalterados.

Tamanhos, contornos e offsets permanecem em **scene metres**, inclusive em PDF vetorial. Uma etiqueta, portanto, imprime em diferentes tamanhos em 1:100 e 1:25. A edição de um rótulo não altera escalas de desenho, enquadramento de câmera, transformações de cena ou símbolos. A tipografia de tamanho de papel e o suporte Unicode mais amplo permanecem um trabalho separado.

## Etiquetas e barras de escala

No modo de layout, selecione uma janela de visualização 2D e escolha **Add Scale Label** ou **Add Scale Bar** na barra de ferramentas Layout. Sem viewport compatível selecionada, a ferramenta usa a única viewport compatível na página ou pede que você escolha. Sob **Properties → Scale annotation**, escolha **Scale Label and Scale Bar** para mostrar os dois. As visualizações ortográficas fixas e gratuitas são suportadas.

Uma viewport fixa utiliza sua escala declarada. Uma viewport livre usa a proporção de metros de mundo para pontos de papel depois que a visão da câmera é instalada em seu quadro de layout. Alterar o zoom de conteúdo ou ajuste pode alterar essa proporção. Panning, zoom do Layout Viewer e escala de exibição o deixam inalterado. O rótulo exibe até duas casas decimais em escalas comuns. A barra usa o mapeamento não arredondado.

Selecione uma anotação para alterar sua fonte, distância, subdivisões, fonte, cores, fundo ou altura da barra. Quando a escala de origem muda, uma barra existente mantém seu comprimento no papel e atualiza a distância mostrada em seus carrapatos. Conjunto **Represented distance** para redimensionar a barra na escala atual. Mova a anotação na página ou use **Transform** e o **Alignment** barra de ferramentas. Escolha unidades de projeto, metros ou pés para as etiquetas de carrapato. A alteração das unidades exibidas preserva a distância representada.

Se a fonte estiver ausente ou sua escala não puder ser resolvida, a folha é exibida **N/A** e Propriedades explica a causa. Escolha outra janela de visualização ou restaure a fonte original. As visualizações de perspectiva não têm escala única de desenho. O projeto mantém anotações não resolvidas. O PDF reporta e omite-os.

Exportar no tamanho do documento do layout. Imprima no tamanho real (100%) e desative o encaixe da impressora ou do visualizador de PDF para que as distâncias de papel impressas permaneçam precisas. As anotações de escala são armazenadas com os layouts do Perastage em modelos PSTG e Layout. Eles estão fora da cena MVR padrão.


Ao reabrir um PSTG, o Layouts reutiliza imagens de visualização correspondentes e regenera automaticamente imagens ausentes ou obsoletas. As legendas de refletor usam símbolos de projeto quando disponíveis. Caso contrário, eles montam desenhos compatíveis do GDTF ou usam uma projeção da geometria completa do refletor. As visualizações de legendas usam orientação de refletor, independente de como cada dispositivo é direcionado na cena.

### Cotas em uma vista

Selecione **Show Dimensions** nas propriedades da viewport para exibir as dimensões confirmadas do projeto. A parte superior exibe XY, as telas frontais XZ e laterais YZ. Cada viewport controla a visibilidade independentemente do visualizador autônomo. Escalas de viewport fixas e gratuitas mudam o espaço ocupado pela geometria no papel. A medição permanece em unidades de cena. Os PDFs de layout incluem dimensões vetoriais e os modelos portáteis de layout mantêm a configuração de visibilidade.

## Filtros de conteúdo e legendas dinâmicas

Selecione uma visualização 2D e escolha **Content filters** em Propriedades ou no editor 2D. As entradas verificadas estão incluídas. Pesquise a lista, inclua ou exclua as entradas de uma categoria ou redefina todos os filtros. Confirme o editor para manter o rascunho. Uma camada oculta, classe, grupo, posição de suspensão, tipo de refletor ou categoria de objeto exclui objetos correspondentes. Exclusões de grupo incluem descendentes. Os itens bloqueados ainda podem aparecer. As dimensões seguem sua própria visibilidade, camada e categoria.

Edite uma legenda e escolha **Entire project** (o padrão para legendas mais antigas), **Linked viewport** ou **Custom filters**. Adicionar uma legenda com uma exibição selecionada vincula-a a esse modo de exibição. As contagens vinculadas seguem os filtros da visualização, mesmo fora da safra da câmera. Os filtros personalizados pertencem apenas a essa legenda. Novos objetos aparecem a menos que sejam excluídos. Um resultado vazio fica vazio. Escolha outra fonte se uma visualização desaparecer. Os IDs de organização ausentes não têm efeito e permanecem listados até serem verificados ou redefinidos.

Mostrar a quantidade, fabricante, modo DMX e total conforme necessário. Um traço indica valores mistos ou contagens de canais por refletor indisponíveis. O total conta luminárias em linhas habilitadas, incluindo linhas cortadas pelo quadro. Tamanho do texto e pontos de uso da altura da linha, com zero para encaixe automático. Os modelos PSTG e Layout mantêm essas configurações. PDF usa o mesmo conteúdo que a visualização. A exportação padrão de MVR mantém a cena completa.

Selecione uma visualização e sua legenda juntos e escolha **Duplicate** para vincular as cópias. Duplicar apenas uma legenda mantém seu link existente.
