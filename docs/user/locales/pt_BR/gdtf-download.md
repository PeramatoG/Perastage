# Download de GDTF

Use **Tools → Download GDTF** para encontrar e baixar perfis de refletor do GDTF Share. O carregamento e os downloads de catálogos on-line exigem uma conta GDTF Share e uma conexão com a Internet.

**Selected GDTF** mostra o fabricante, o refletor e o modo DMX. Selecione uma linha para ver a sua **Revision ID** no painel de detalhes. A caixa de diálogo salvar é aberta após a transferência para que possa sugerir o nome enviado pelo GDTF Share. Se o servidor não fornecer nenhum nome de arquivo utilizável, o Perastage sugere um nome legível do fabricante e modelo.

**Model File** mostra o nome do pacote independentemente do armazenamento interno. A mudança de modos deixa o pacote intacto. A exportação MVR usa nomes de arquivos portáteis e adiciona um sufixo quando os nomes colidem. Mantenha um PSTG para reter os nomes originais e informações de revisão, mesmo quando exportar sem UserData estendido.

Em **Resolve GDTF source conflicts**, role para revisar listas longas. O registro do aplicativo registra a fonte do catálogo e as decisões correspondentes. Com a inferência habilitada fora da correspondência rigorosa, um fabricante correspondente, FixtureTypeID, identidade do modelo, nome curto declarado, modo e pegada podem identificar uma revisão para download para validação. O perfil baixado ainda deve passar o modelo completo e as verificações de compatibilidade.

Em **Preferences → GDTF**, escolha a prioridade de revisão, combinando rigor, comportamento de revisão e nível de detalhe. A última revisão compatível é preferida por padrão. Pesquisas apenas para fabricantes excluem uploaders desconhecidos. Uma contagem de canais iguais por si só não estabelece compatibilidade de modo. O catálogo temporário é utilizável offline por menos de 24 horas. Os perfis salvos em projetos ou bibliotecas não expiram.

Por padrão, salvar o projeto lembra substituições de modo único explicitamente confirmadas e validadas no dicionário de refletor. Ligações conflitantes são deixadas inalteradas. Esta opção pode ser desativada. Powered por [GDTF](https://gdtf-share.com/).

## Encontre um perfil

1. Abra **Tools → Download GDTF**. Um catálogo em cache utilizável é aberto imediatamente; sem um, faça login para carregar o catálogo. Cancelamento de login inicial cancela a operação.
2. Pesquisa por fabricante, refletor, UUID, revisão ou nome do modo DMX. Todas as palavras de pesquisa devem corresponder, em qualquer ordem; Filtros de fabricante e luminária estreitam os resultados.
3. Selecione uma revisão e revise seus modos criador, datas, tamanho, identificadores e DMX com pegadas de canal antes de baixar.
4. Baixe o perfil selecionado e verifique a definição e o modo do dispositivo em seu projeto ou dicionário.

## Navegação em cache e offline

Um novo catálogo é reutilizado por duas horas. Os dados em cache de outro são atualizados em segundo plano enquanto a navegação permanece disponível; uma atualização com falha mantém os resultados em cache utilizáveis. A navegação em cache funciona offline sem login. Os downloads exigem autenticação online e aguardam o término de uma atualização ativa.

Um download falhado ou cancelado preserva um perfil de destino existente.

## Credenciais e perfis locais

As senhas usam a loja de credenciais segura do sistema operacional quando disponíveis. Se a loja de tempo de execução não estiver disponível, o Perastage avisa e pode usar credenciais para a operação atual sem persistir a senha. Você pode precisar inseri-lo novamente em uma sessão posterior. O nome de usuário pode ser lembrado como uma dica de login.

Use **Tools → Edit dictionaries** para gerenciar mapeamentos de perfil e **Tools → Open user library folder** para encontrar conteúdo local. Ver [solução de problemas de credenciais](troubleshooting.md#credenciais-do-gdtf-share) se as senhas não forem retidas.

## Resolver perfis durante uma importação de MVR

Continue usando a caixa de diálogo de origem MVR/App/Download. O Escolha do Download abre a fila de importação com sugestões de catálogo seguras e MVR disponível ou fallbacks de aplicativos. Selecione uma linha para inspecionar revisões classificadas e avisos de compatibilidade. Você também pode alterar linhas de sucesso. **OK** permanece habilitado enquanto a fila está ociosa: ela processa seleções pendentes e fecha quando terminam. Durante a análise e downloads, ele é desativado. Novas falhas ou escolhas não resolvidas mantêm a fila aberta para revisão. Não há um botão de aplicação separado. As escolhas aceitas aplicam-se a todas as instâncias desse tipo de refletor.

Escolhendo **Download** solicita um arquivo de repositório quando há uma correspondência de modelo inequívoca, mesmo que o nome do modo MVR seja diferente do catálogo. Por exemplo, `DMX Mode` não impede o download do ELP PAR com `Basic` e `Compact` modos. O modo DMX é atribuído automaticamente após o download, sem um selecionador ou confirmação de compatibilidade. Prioridade é: o nome do modo MVR (ignorando caso, espaços e pontuação), um modo exclusivo com a contagem de canais do perfil original, em seguida, um modo exclusivo inferido a partir de espaçamento de patch igual repetido quando essa contagem é desconhecida. Os detalhes mostram quais evidências foram usadas. Selecionar outro candidato a catálogo ou usar a pesquisa de catálogo completo segue a mesma atribuição de modo automático; os modos de catálogo ausentes são resolvidos a partir do pacote baixado.

**Preferences → GDTF → Preselect and apply best matches requiring review** é habilitado por padrão. A **Review required** linha mostra o perfil e modo sugeridos, com o ID de revisão em detalhes. Por exemplo, uma importada `Mode 2` pode sugerir `Mode2: Full 1Group 16bit`. Reveja a seleção ou escolha outra fonte. **OK** downloads faltando revisões e verifica o pacote real antes de aplicá-lo. Essas sugestões nunca fecham a fila automaticamente ou criam mapeamentos de dicionários confirmados. Desative a opção de manter a seleção anterior de fallback. Correspondência rigorosa e a configuração de inferência ainda se aplicam.

Ao revisar as correspondências, a fila pode ignorar etiquetas de embalagem, como `Boxed` se o fabricante e o modelo concordarem. Ele pode propor um modo com um canal extra quando o patch o suporta. O espaçamento repetido é medido separadamente em cada universo. Uma única lacuna pode suportar um perfil com apenas um modo. Verifique a sugestão antes de pressionar **OK**. Os endereços DMX permanecem inalterados.

Se o console acrescentar o modo DMX ao nome da família, a fila poderá sugerir uma variante óptica compatível com o fabricante, o modo e o número de canais. Para um modo numérico como `8` com oito canais, a preferência é pelo modo nativo em vez de uma emulação explícita. Confira as funções dos canais antes de aceitar. Com a pré-seleção ativa, em caso de empate a fila seleciona sempre o mesmo modelo ou modo compatível e exibe um aviso de revisão. Você pode alterar a seleção antes de confirmar.

Selecionar uma revisão carrega o GDTF correspondente. Os seletores de modo ficam desativados durante o download e a validação. Escolha um modo do arquivo ou troque a fonte antes de clicar em **OK**. A fila reutiliza os downloads e remove cópias não utilizadas ao fechar. Com uma anotação de lente no fim do nome, é possível sugerir uma revisão se fabricante, modelo base, modo e número de canais coincidirem.

Quando um console lista dois modelos alternativos e um modo numerado, a fila pode propor um modelo de catálogo compatível para revisão. Verifique o modo antes de pressionar OK. O espaço entre endereços corrigidos é uma dica. Espaço insuficiente ou endereços sobrepostos não impedem a atribuição de perfil ou movem luminárias para outros endereços. Verifique o patch para conflitos após a importação.

Se não for possível sugerir um modo, o arquivo permanece baixado e o perfil e os modos originais do MVR permanecem selecionados. A disputa explica esse fallback; **OK** pode continuar sem escolher um modo. **Choose DMX mode...** continua a ser uma substituição manual opcional. Vários modos importados são preservados em vez de desmoronados em um.

Cada linha tem mutuamente exclusivo **MVR**, **Perastage** e **Selected file** caixas de seleção. As fontes indisponíveis estão desativadas. O MVR preserva os modos de instância importados; o Perastage seleciona um perfil de biblioteca disponível; O arquivo selecionado restaura a última escolha baixada ou local. A mudança de volta para um arquivo baixado reutiliza seu pacote validado. **Downloaded; identical to original MVR** significa que os bytes baixados foram comparados com o perfil incorporado e correspondidos exatamente; um nome compartilhado ou FixtureTypeID não estabelece igualdade de arquivos.

Use **Search GDTF Share...** para selecionar uma revisão do navegador de catálogo completo existente, ou **Load local GDTF...** para validar e copiar um perfil local para os recursos da importação. Perfis locais compatíveis também recebem um modo automaticamente quando a evidência importada identifica um. Caso contrário, uma escolha de modo manual está disponível. Revise quaisquer diferenças de modelo, modo ou pegada. O arquivo local original permanece inalterado. Fontes de fallback disponíveis podem ser selecionadas explicitamente na mesma linha.

A opção **Close GDTF download window automatically when finished** está disponível apenas em **Preferences → MVR Import/Export** e inadimplentes para desligar. Com opções concluídas automáticas e habilitadas para fechamento, seguras continue a importação diretamente. Resultados ambíguos ou fracassados permanecem abertos para revisão.

Os nomes de arquivo originais do GDTF Share são decodificados uma vez da resposta HTTP, incluindo codificados `@` separadores. Os nomes de arquivos locais mantêm seus caracteres literais.

A fila mostra a atividade de catálogo/inscrição, tempo decorrido, progresso da análise pelo tipo de luminária e bytes de download. O Green indica um download, reutilização ou seleção local bem-sucedida; âmbar indica um MVR original ou fallback de aplicativo; vermelho indica uma falha ou perfil não resolvido.

Os candidatos listam todos os modos disponíveis e suas contagens de canais. Os metadados de catálogo ausentes são mostrados como indisponíveis, em vez de zero canais, e são atualizados a partir do pacote real após o download. O modo importado e sua contagem de canais conhecida aparecem nos detalhes. A inferência de patch requer pelo menos dois intervalos adjacentes iguais no mesmo universo, sem endereços duplicados ou inválidos ou luminárias intervenientes de outro tipo. Ele nunca substitui uma contagem de canais original conhecida ou quebra um laço entre os modos com a mesma pegada. As lacunas podem incluir endereços não utilizados e pegadas iguais não garantem funções iguais de canal DMX.

**Cancel**, **Escape** e o botão fechar a janela parar a fila e continuar importando com os perfis e modos MVR originais para todas as suas linhas. Isso descarta todas as substituições de fila, incluindo downloads concluídos e seleções locais. Uso **OK** para aceitar os resultados.

**OK** também tenta downloads fracassados. Para continuar com um perfil original após uma falha, selecione seu **MVR** fonte e imprensa **OK**. O cancelamento da autenticação impede as tentativas restantes sem repetir a caixa de diálogo de login para cada linha.

As substituições de arquivo local e de biblioteca de aplicativos são mantidas com a cena. Salvar um projeto incorpora os perfis e modos selecionados em seu `scene.mvr`; reabertura e posterior exportação de MVR não precisam de GDTF Share ou do diretório de download original. Mover o projeto salvo mantém esses recursos com ele. Se um GDTF atribuído ficar indisponível ou inválido, salvar/exportar relatórios um erro e retiver o arquivo salvo anterior. Restaurar esse recurso selecionado ou escolher explicitamente outro perfil; Perastage não o substitui silenciosamente por um dummy ou a definição importada original.

A correspondência equilibrada pode inferir um modo DMX compatível. Linhas laranja distinguem os modos inferidos de escolhas que exigem revisão. Desative a inferência ou solicite um novo catálogo nas preferências do GDTF. Para leitores rigorosos de MVR, salve um PSTG primeiro e escolha **Omit extended UserData** durante a exportação autônoma. Isso exclui blocos de provedores povoados, incluindo dados de terceiros, dessa cópia.

## Substituir perfis na cena atual

Selecione refletores editáveis na tabela Fixtures ou em um visualizador. Clique com o botão direito do mouse em um dispositivo selecionado e escolha **Find replacement in GDTF Share...**. O manual **Replace fixtures...** comando ainda está disponível. Diferentes perfis ou modos de origem obtêm linhas separadas, mesmo quando o modelo exibido é idêntico.

**Downloaded** conta pacotes. **Ready** conta escolhas validadas para a fila. Escolha **Keep current** para pular um grupo, incluindo um grupo sem perfil. Verifique os modos propostos antes de pressionar **OK**. Este comando sempre aguarda a confirmação. **Cancel** deixa as ligações inalteradas. Uma quebra incompatível, limite de universo ou conexão de rede mantém essa instância em seu perfil atual. Expanda os detalhes do resultado para ver os UUIDs afetados. Um **Undo** restaura todo o lote.
