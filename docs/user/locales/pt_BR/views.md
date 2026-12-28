# Vistas

Use o 3D para verificar relações espaciais e orientações, e 2D para verificar planos, posições e legibilidade. Mostrar painéis de visualizadores ocultos de **View**.

## Navegador de cena

Abra **View → Scene Navigator** para mostrar o painel acoplável. **Layers** mantém a visibilidade da camada existente e os controles de camada ativa. **Classes**, **Groups** e **Positions** cada um tem um campo de busca e um **Actions** menu. A pesquisa só altera as linhas no painel. A busca em grupo continua combinando os ancestrais das linhas.

Cada guia tem botões de ícone para adicionar, renomear, excluir e abrir **Actions**. Em Grupos, o botão excluir desgrupa e mantém os objetos. Escolha **View Members...** em Ações para ver nomes, tipos e UUIDs. Um resumo de grupo também inclui membros de grupos aninhados.

Use **Assign Scene Selection** para atribuir uma classe MVR ou posição de suspensão. Selecione **Unclassified** ou **Unassigned** para limpar essa relação. **Select Members** substitui a seleção de cena pelos membros editáveis. Os nomes podem se repetir, então verifique o UUID mostrado para a definição selecionada. Reatribuir ou limpar membros antes de excluir uma definição. Referências MVR mantidas podem impedir a exclusão. Em Data Views, escolha o **Organization** predefinição para mostrar **Class** e **Parent Group**. Duplo clique **Class** ou **Hang Pos** para atribuí-lo pela UUID. **Parent Group** mostra o pai imediato.

O menu de grupo separa a seleção de um grupo, a seleção de seus filhos diretos e a seleção de objetos descendentes. **Ungroup** mantém o conteúdo no lugar e os promove para o pai do grupo. **Remove Scene Selection from Groups** move os objetos selecionados para sua camada nas mesmas posições do mundo. As edições de grupo mantêm objetos em sua camada atual.

O equipamento calcula os totais separadamente para cada posição UUID. Se os dados legados forem ambíguos, os totais afetados não estão disponíveis e as cargas automáticas permanecem inalteradas. Uso **Resolve Extra Weight…** em Rigging para atribuir um peso extra legado a uma posição. As cargas manuais existentes são preservadas.

Clique duas vezes na coluna **Active** para definir a camada de novos objetos e cotas. A marca verde indica a camada ativa. **No Layer** é um destino válido. Ctrl/Cmd-click ou Shift-click para selecionar várias camadas sem alterar a camada de criação. Delete remove essas camadas e seu conteúdo juntos. Camadas bloqueadas e nenhuma camada são protegidas. Desfazer restaura o lote.

Clique duas vezes em um refletor em qualquer visualizador para editar seu nome, camada, ID e endereço em uma etapa. Mover um refletor agrupado para outra camada requer confirmação. Clique com o botão direito do mouse em refletores no visualizador ou na tabela Fixtures para **Replace fixtures...**.

Em Camadas, **No Layer** fica em primeiro lugar. Use o menu de ação Camadas para **Show all layers** ou **Hide all layers**, incluindo No Layer. Ambas as ações podem ser desfeitas.

Use **Show entire scene** no menu de ação em qualquer guia Navigator também para limpar o filtro Tipo de refletor de resumo. **Hide entire scene** esconde todas as camadas.

Use o olho em **Visible** para mostrar ou esconder uma camada. Use o cadeado em **Editable** para trancá-lo ou desbloqueá-lo. O nome é escurecido quando a camada está escondida ou bloqueada. Ambos os controles também estão disponíveis no menu de contexto da camada.

Camadas, classes e posições mostram separados **Visible** e **Editable** controles sobre definições reais. O menu Ações em cada guia também aplica alterações em toda a dimensão ou a cena inteira. Mostrar a cena limpa o filtro tipo dispositivo de síntese. Desbloquear a cena deixa a visibilidade inalterada. Os filtros interativos da viewport são separados da visibilidade de autoria de um layout.

Visíveis e Editáveis são as duas primeiras colunas por padrão em Camadas, Classes e Posições. O olho em **Summary – Fixtures** controla a visibilidade do tipo luminária. Objetos bloqueados visíveis ainda podem ser selecionados e inspecionados. Eles não têm nenhum aparelho de movimento, e Position Tool mostra suas coordenadas como somente leitura.

Em Grupos, use o olho e o cadeado ao lado dos detalhes do grupo selecionado. Eles mudam as próprias bandeiras do grupo. Os detalhes identificam quaisquer restrições herdadas. Linhas de resumo como **Unclassified** e **Unassigned** deixar as células de acesso vazias.

## Edição das seleções nas tabelas

Selecione linhas e ative a célula para editar a seleção em conjunto. Em **Dimensions**, uma edição de distância mantém cada primeiro ponto e move seu segundo ponto ao longo de sua própria direção medida. Ative uma célula de camada, cor, fonte ou escolha para alterar essa configuração. Os alvos protegidos impedem toda a edição. Uso **Undo** uma vez para reverter.

Em **Focus Points** e **Video**, ativar um nome, camada, classe ou célula de transformação mundial para editar objetos modelados. Uso **Inspect** para configurações específicas do dispositivo e registros de origem retidos. Campos numéricos suportam entrada relativa, como `++1` e intervalos como `1 thru 5`. Os campos de função mantêm essas expressões como texto. Em Suportes, **MVR Function** é independente do **Hoist function** classificação.

## Pontos de foco e vídeo

Abra **Focus Points** ou **Video** em **Data Views**. Uso **Add**, **Add screen**, ou **Add projector** e coloque o objeto na viewport ativa. Os botões de ação quadradas mostram seus nomes no hover. Em **Focus Points**, clique em um marcador em qualquer viewport para selecioná-lo. Arraste o marcador para movê-lo com **Drag Move** habilitado e o ponto desbloqueado. Os marcadores salvam como geometria no projeto e viajam com arquivos MVR exportados. Uma nova tela tem uma face de 2 × 1.125 m e uma profundidade de 50 mm. Uso **Object Properties** para editar o nome, o mundo transformar, classe ou camada. Objetos de cena comuns existentes ficam em **Objects**.

Selecione um ou mais refletores e abra **Object Properties → Organization → Focus Point** para atribuir um ponto existente ou escolher **None**. A atribuição é uma referência para intercâmbio e deixa posições de refletor, rotações e valores de DMX inalterados. O **Focus Points** tabela mostra quantos luminários ligam a cada ponto. **Select linked fixtures** seleciona seus refletores. Excluir um ponto referenciado dessa tabela pede antes de limpar os links. Os equipamentos dependentes protegidos impedem a exclusão.

Use **Edit video sources** para editar metadados de origem padrão ou projeções de projetor. Escolha uma fonte de arquivo para copiar um arquivo de mídia nos recursos do projeto. NDI, CITP e nomes de dispositivos de captura são armazenados como metadados. Dispositivos de vídeo são para planejamento e troca de arquivos, sem reprodução de mídia. Dispositivos importados complexos podem ser marcados **Retained (read only)**. Inspecione o registro de origem em **Video**. Eles são mantidos em arquivos MVR e de projeto, incluindo sua estrutura infantil de autoria. A tabela Vídeo não calcula pegadas de patch.

## Propriedades do objeto

Abra **View → Object Properties** no espaço de trabalho 2D ou 3D. Selecione objetos de uma viewport, de um Data View ou do Scene Navigator. O painel começa escondido. Você pode acoplá-lo, flutuá-lo ou fechá-lo. O Perastage lembra sua visibilidade, colocação e seções colapsadas como configurações pessoais. O modo de layout mantém seu próprio painel de propriedades.

Edite nomes e posições mundiais para refletores, treliças, suportes e objetos. A seção Transformar grupos X, Y e Z juntos e mostra Rolar, Pitch e Yaw em uma linha separada. Enter aplica um valor digitado e Esc descarta um rascunho. Use as setas ao lado de um campo para passar por 0,001 m, 0,01 pés ou 1 °. Setas de posição movem cada objeto selecionado pela mesma quantidade, preservando compensações. A rotação é editável para um objeto. Escolha uma posição de classe ou suspensão na sua lista suspensa quando disponível. Nomes duplicados incluem um identificador para que você possa escolher a definição correta. Para um refletor editável, aberto **DMX and GDTF** para selecionar um modo e editar o universo e canal em uma linha. As setas ajustam cada componente de endereço de forma independente. Digite 0 em qualquer campo para despatchar o endereço principal. A contagem de canais segue o modo selecionado e é somente leitura. Use as flechas ao lado **Fixture ID** e **Unit Number** para passar cada identificador de forma independente. O **Layer** lista move um objeto selecionado para uma camada diferente, mantendo sua posição mundial. Movendo um objeto agrupado pergunta antes de removê-lo do grupo.

Use **Physical and Rigging** para editar o poder e o peso do refletor. O peso segue as unidades de massa selecionadas. Em **Appearance**, escolha uma cor de tipo ou o filtro de cor MVR individual de um refletor. O painel pergunta antes de aplicar potência ou peso a outras luminárias do mesmo tipo, ou tipo de cor para luminárias do mesmo tipo e modo. Os campos de texto sombreados são somente leitura.

Várias seleções mostram campos comuns e identificam valores mistos. Inserir um novo valor compartilhado edita toda a seleção em uma etapa de Desfazer. Linhas de grupo estão disponíveis para inspeção. Objetos bloqueados permanecem legíveis, e uma seleção que inclua um objeto protegido não pode ser editada como um lote. Campos somente leitura e valores de recursos indisponíveis indicam o que o projeto atual pode fornecer.

## Navegue e reveja

Em 3D, arraste para a órbita, Shift-drag ou middle-drag para pan, e use a roda para ampliar. Clique com o botão direito e escolha **Render style** para uma apresentação diferente, incluindo coloração de tipo, camada ou universo.

Em 2D, arraste espaço vazio para pan e use a roda para ampliar. Selecione elementos de cena para cruzar suas linhas em Calendários, Treliças, Suportes e Objetos. Clique duas vezes em uma célula dentro de uma seleção múltipla para editar essa coluna para as linhas selecionadas.

## Menus de contexto

Clique com o botão direito do mouse em um elemento de cena para suas ações suportadas. Oferta de refletores **Edit Fixture...**, **Edit DMX Patch...**, seleção por tipo ou posição correspondente e **Position Tool**. Trusses usam o editor de treliça existente; objetos primitivos suportados oferecem seu editor existente e conversão de modelo, quando disponível. Suportes em 2D oferecem ações de seleção aplicáveis e a Ferramenta de Posição. O **Supports** tabela inclui todos os suportes MVR, incluindo iças. O resumo agrupa-os pela sua função MVR e lista suporta sem função separadamente. **Supports** e **Supports Weight** em Rigging são totais para todos os suportes em cada posição. A distribuição da carga da grua está disponível separadamente.

O botão direito do mouse em um elemento já selecionado preserva a seleção completa e seu pedido. Editores individuais atuam sobre o elemento clicado. Grupo, desgrupar, **Duplicate** e Excluir usar a seleção atual. Escolha **Duplicate** para copiar a seleção e começar a colocá-la nessa viewport. Clique para colocar a cópia ou clique com o botão direito para cancelar a colocação. Clique com o botão direito do mouse em um elemento não selecionado para selecioná-lo com o comportamento atual do grupo. A tabela ativa limita a escolha, a menos que **Cross-table Actions** está habilitado.

Os menus de espaço vazio preservam a seleção e mantêm os atalhos de seleção de tipo/posição. 3D também mantém **Render style** e **Export image...**. Escape descarta um menu sem editar a cena. Um drag não abre um menu. Durante a colocação contínua ou seleção de ponto de linha, o botão direito do mouse cancela a operação ativa. As edições de patches validam o endereço, preservam as atribuições de quebra do DMX e desfazem como uma operação; cancelar um editor ou aceitar valores de patch inalterados não adiciona entrada de desfazer. Os editores de visualização de layout somente para câmera não expõem a edição de contexto de cena.

## Ferramenta de posicionamento

Abra **View → Position Tool** no espaço de trabalho 2D ou 3D. Acoplar, flutuar, redimensionar ou ocultar o mesmo painel; sua colocação e visibilidade são salvas com o espaço de trabalho. Sem seleção, os campos de coordenadas são desativados.

Os campos de três eixos compartilham uma linha flexível em um painel de altura compacta. O painel é mostrado por padrão abaixo Resumo na barra lateral direita em 2D e 3D. As setas ao lado de cada eixo movem cada alvo efetivo em 1 mm por clique em unidades métricas ou 0,01 pés em unidades imperiais, preservando valores mistos e precisão armazenada. Cada clique é desfazível.

X, Y e Z são coordenadas mundiais absolutas do ponto de inserção. Edite um campo e pressione Enter ou deixe o campo para aplicá-lo; os outros eixos, rotação e escala permanecem inalterados. Escape cancela uma edição não comprometida. Cada edição concluída é uma etapa de desfazer. A entrada inválida ou vazia não move nada.

Para várias seleções, as coordenadas compartilhadas aparecem normalmente e as coordenadas mistas estão vazias. Inserir um valor atribui essa coordenada absoluta a cada alvo efetivo de forma independente. Seguem-se crianças agrupadas **Selection & Movement** preferências.

Pequenos quadrados vermelhos marcam os pontos de inserção efetivos no visualizador 2D interativo nas vistas superior, inferior, frontal e lateral. Eles permanecem no mesmo tamanho de tela e são excluídos de capturas, layouts impressos e exportações. Não há marcadores em 3D.

Seguem-se unidades de distância **Preferences → Units**: metros com três decimais, ou o formato de pés imperiais existentes. Sufixos de unidade e entrada de pés/polegadas são aceitos. O arredondamento de exibição não altera as posições armazenadas.

## Mova-se e selecione

- **Drag Move** permite o arrastamento do botão esquerdo das seleções de cena; ele é desativado por padrão.
- **Axis Lock** restringe o movimento. A desativação permite o movimento 2D livre ou movimento em um plano voltado para a câmera em 3D.
- **Local Axes** altera os eixos de transformação do viewport.
- **Magnet** snaps âncoras compatíveis enquanto move ou insere elementos.
- Em 3D, passar e clicar em considerar apenas a categoria da tabela ativa por padrão. Por exemplo, uma treliça atravessando um refletor na tela não pode interceptar uma escolha em Jogos.
- **Cross-table Actions** permite que as ferramentas de viewport segmentem tipos de objetos além da tabela ativa; ela é desativada por padrão.

Segue-se movimento agrupado [Seleção & Preferências de movimento](preferences.md#seleção-e-movimento). Revise a posição final em ambos os pontos de vista e use o Undo, se necessário.

Consulte [Atalhos e barra de comandos](shortcuts-and-command-bar.md) para entrada de teclado, mouse e Console. Para páginas para impressão, use [Layouts e PDF](layouts.md).

## Etiquetas dos refletores

Clique com o botão direito do mouse em um refletor editável em 2D, 3D ou na tabela Fixtures e escolha **Edit Fixture Labels...**. O botão direito do mouse em um refletor selecionado mantém a seleção. Em um editor de visualização de layout, isso altera apenas sua apresentação local. Você também pode abrir o editor nas configurações de Visualização 2D.

**Auto Zoom** encaixa o símbolo e texto visível, incluindo contornos. Gire a roda sobre a visualização para ampliar o ponteiro ou arraste com o botão do meio para pan. Qualquer gesto desativa o encaixe automático. **Fit View** enquadra tudo uma vez. Verifica **Auto Zoom** para retomar o encaixe após as edições. A câmera congela durante um arrasto de etiqueta. Apenas arrastar o rótulo selecionado com o botão esquerdo altera seus deslocamentos.

Pressione Enter em um campo numérico para atualizar o rascunho e continuar editando. Conjunto **Rotation** separadamente para cada campo e visualização. Ângulos positivos giram no sentido anti-horário sobre a âncora alinhada após a aplicação de deslocamentos. Os graus negativos e fracionários também funcionam. Vistas mais antigas do Bottom herdam o lado até ser personalizado. Destaques de perspectiva usam ângulos superiores no espaço da tela.

Escolha **Project defaults** ou **Selected project fixtures**, em seguida, escolha Top, Front, Side ou Bottom e verifique os campos que você precisa. A visualização usa um símbolo de projeto / GDTF resolvido quando disponível; um espaço reservado marcado aparece de outra forma. Para vários refletores, a visualização mostra que o primeiro refletor e as edições afetam toda a seleção.

A lista agrupa campos por identidade (nome, Fixture ID, MVR Fixture ID, número de unidade, tipo, fabricante, categoria), DMX (endereço, modo, pegada), organização (camada, classe, grupo imediato, posição de suspensão, ponto de foco) e dados técnicos (função, filtro de cor, peso e potência). Somente os três campos originais herdam a visibilidade do legado. Selecione uma linha para estilizá-la e marque a caixa para exibi-la. Valores ausentes não deixam nenhum texto. Um Ponto de Foco vinculado pode ser escondido e ainda nomeado.

O ID de refletor mantém o ID de seleção numérico. O MVR Fixture ID mostra o texto de origem. A pegada usa a quebra primária validada do modo selecionado. **Function** é editável para luminárias desbloqueadas em Propriedades e como uma coluna de Luminárias opcional. O filtro de cor mostra a cor MVR de autoria em hex, independente da cor do plano. Não identifica um gel comercial.

Perfis de layout sobrepõem estilos de projeto. Uma janela de visualização pode substituir o perfil e, em seguida, substituir os refletores individuais. Novos campos exigem um leitor de apresentação versão 5. Mantenha um backup antes de usar estilos estendidos com lançamentos mais antigos.

Cada campo suporta visibilidade, Regular ou Negrito em Perastage, Noto Serif, Source Sans 3 ou Noto Sans Mono, tamanhos de metro de cena fracionada, cor, uma âncora limitada a símbolos, alinhamento e deslocamentos X/Y numéricos. Cada campo tem um interruptor de contorno independente, cor e espessura em metros de cena; visualização, visualizador e PDF usam os mesmos glifos posicionados. O halo na tela e o esboço do PDF seguem esses glifos. Novos estilos padrão para um raio de 0,004 m. Na tela, isso mapeia para um halo de um framebuffer-pixel, independente do zoom; valores maiores aumentam proporcionalmente seu peso da tela. A pré-visualização do editor usa a mesma política de pixel, incluindo a conversão de alto DPI. PDF mantém o raio físico de autoria em metros de cena. Os valores de espessura salvos são retidos. Os nomes do refletor mantêm a quebra tradicional após cada duas palavras delimitadas pelo espaço, incluindo depois de mover ou estilizar o campo Nome; essa regra de compatibilidade é fixada atualmente. Alterar apenas uma propriedade de tinta preserva a posição exibida e a precisão completa do deslocamento armazenado. Positivo Y se move para cima. Arraste o texto selecionado na visualização para posicioná-lo; Escape cancela o gesto. Os fundos brancos/escuros afetam apenas a visualização, com contornos de luz somente de exibição em fundos escuros. **Apply** atualiza a janela de visualização 2D visível enquanto a caixa de diálogo permanece aberta e confirma uma etapa de desfazer; **OK** aplica e fecha; **Cancel** descarta edições desde a última Aplicação. **Reset to Default** limpa as substituições do escopo atual: os refletores selecionados herdam os padrões do projeto, enquanto os padrões do projeto retornam à configuração legada existente. Aplicar a redefinição para mantê-lo.

Abra o selecionador de fontes e passe o mouse ou use as teclas de seta para visualizar uma família. Clique ou pressione **Enter** para colocar a fonte no rascunho. **Escape** ou um clique externo restaura a aparência anterior do draft.

Abrir o editor não modifica as configurações. Escolha uma família instalada empacotada ou compatível e use o Bold ou o Italic onde o rosto está disponível. O editor, o viewport 2D e o Layout compartilham as posições e contornos do glifo. Tamanhos permanecem em metros de cena. A visualização se encaixa em seu próprio quadro, de modo que sua ampliação na tela pode diferir. Exportação de PDF relata quaisquer substituições de fonte necessárias. Ver [Fontes instaladas e portabilidade](layouts.md#fontes-instaladas-e-portabilidade) e [estilos de etiqueta de refletor reutilizáveis](layouts.md#estilos-reutilizáveis-de-etiquetas-de-refletores).

## Alinhamento dos objetos da cena

Use o compartilhado **Alignment** barra de ferramentas no espaço de trabalho de cena 2D ou 3D. Selecione pelo menos dois alvos de cena eficazes em um visualizador ou nas tabelas de cena. Escolha **Extents**, **First selected** ou **Last selected**, então clique **Align Top**, **Align Bottom**, **Align Left**, **Align Right**, **Center Horizontally** ou **Center Vertically**. Primeiro/último refere-se à ordem de seleção entre os tipos de objeto; a referência permanece fixa. Remover e selecionar um objeto novamente o torna mais novo. As adições em massa usam o pedido UUID estável, enquanto a classificação da tabela preserva o pedido prévio.

Em 2D os indicadores X, Y e Z seguem a visualização (XY para Top, XZ para Front e YZ para Side). Em 3D selecione um eixo para se mover ao longo dele ou dois para se mover nesse plano mundial. Com nenhum ou todos os três selecionados, o arrasto livre segue a tela. A opção Axis Lock separada ainda escolhe a direção de arrastar automaticamente. Desligue-o para arrastar livremente. O magnet skips sai dos eixos permitidos. Se um avião estiver de borda, orbite antes de se arrastar. O alinhamento sempre usa um plano, começando com XY e mantendo o último plano quando as alternâncias não especificam um. As visualizações padrão também definem o plano de alinhamento, a menos que dois eixos sejam selecionados. O alinhamento preserva a terceira coordenada, rotação e escala.

O panning 3D usa a profundidade sob o ponteiro no início do gesto, caindo de volta para o alvo da câmera sobre o espaço vazio.

Os grupos seguem as mesmas preferências de movimento que arrastar; um grupo e seus filhos selecionados nunca são movidos duas vezes.

Escolha **Align using geometric bounds** (padrão) para alinhar bordas físicas e centros, ou **Align using insertion points** para alinhar as origens do mundo do objeto. Estes dois botões de ícones são mutuamente exclusivos e funcionam com cada referência e plano. Com referências e pontos de inserção First/Last, Esquerda/Direita/Centro horizontalmente produzem o mesmo resultado, assim como Top/Bottom/Center verticalmente. Com as extensões, as operações de borda usam a coordenada de ponto mínima / máxima selecionada e as operações do centro usam seu ponto médio. Um grupo promovido usa sua própria origem mundial, movendo seus descendentes juntos. O alinhamento do ponto de inserção não precisa de geometria do modelo; é uma escolha explícita, nunca um retorno automático para limites ausentes.

Um alinhamento alterado é um passo de desfazer. Repetir uma operação já satisfeita não cria histórico. No modo de limites geométricos, a geometria física ausente cancela toda a operação; consulte diagnósticos para o UUID/recurso afetado. As gruas de manequim sem geometria física não podem ser alinhadas por extensões. O alinhamento de layout não está incluído.

## Cotas persistentes

Abra **Dimension Tool** ao lado das duas ferramentas de medição na barra de ferramentas 2D. O botão principal usa o último tipo, inicialmente alinhado. Sua flecha e **Tools → Dimensions** oferecer dimensões Horizontais, Verticais e Alinhadas, **Manage Dimensions…**, e **Create Dimension from Measurement**. Clique nos dois endpoints, mova para definir o deslocamento da linha e clique para confirmar. Segure o Ctrl ao colocar endpoints para encaixar no centro de um item de cena. Pressione Escape para cancelar.

Use **Manage Dimensions…** para abrir a tabela Dimensões, incluindo entradas ocultas. Selecione uma linha ou escolha a anotação visível em qualquer visualizador enquanto a guia Dimensões estiver ativa ou As ações de tabela cruzada estiverem ativadas. Em 2D, arraste qualquer alça de ponto de extremidade, mova a linha de dimensão com a alça central ou arraste do texto ou uma linha de extensão para mover toda a anotação. Em 3D, selecione uma anotação e edite suas coordenadas em **Object Properties**. Entrar em uma distância medida mantém o primeiro ponto e ajusta o segundo dentro do plano de medição. Coordenadas e aparência também podem ser editadas na tabela ou Propriedades. Valores mistos são mostrados explicitamente. Copiar, colar, duplicar e excluir seleções de dimensão nativa, com uma etapa de desfazer por alteração aceita.

Principais medidas XY, Frente mede XZ e Side mede YZ. As dimensões horizontal e vertical usam um eixo. As dimensões alinhadas usam a distância projetada entre os dois pontos. Mover ou excluir um objeto usado para estalar deixa os endpoints no lugar.

As novas cotas usam a camada ativa. Reatribua-as na tabela ou Propriedades do objeto. As camadas bloqueadas protegem as edições. Alternar a renderização de dimensões de forma independente através **Show Dimensions** em 2D, **View → Show Dimensions in 3D**, e cada viewport de layout. As dimensões visíveis estão incluídas em PDFs vetoriais aplicáveis e o PSTG salva as anotações com o projeto. A troca de MVR omite-os.
