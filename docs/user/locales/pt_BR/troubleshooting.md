# Solução de problemas

## Problemas ao abrir e importar MVR

Confirme a extensão é `.mvr`, tente outro arquivo para isolar o problema e revisar mensagens de importação no Console. Use o [Inspetor](inspector.md) para examinar um pacote externo sem importá-lo. Para conflitos de mesclagem, consulte [Abrir arquivos MVR](opening-mvr-files.md).

## Jogos de GDTF ausentes ou incorretos

Verifique a definição de refletor e o modo DMX selecionado. Uso **Tools → Download GDTF** para perfis e **Tools → Edit dictionaries** para mapeamentos locais. Reabra e revise a cena após corrigir perfis ausentes. Revise o Modelo selecionado no Editor de Fixture; os símbolos do projeto são armazenados de forma independente no PSTG.

## Biblioteca do usuário

Use **Tools → Open user library folder**; no Windows o padrão é `%LOCALAPPDATA%\Perastage\library\`. Confirme que seu perfil de usuário é gravável e faça backup de conteúdo personalizado antes de substituir arquivos. Editar arquivos de biblioteca de usuários em vez de padrão instalado.

## Problemas de layout e PDF

Selecione um layout não vazio, verifique seus quadros e orientação e verifique o conteúdo da cena/mesa antes **File → Print Layout...**. Escolha um destino gravável e um nome de arquivo não vazio. Reveja o PDF exportado; ver [Layouts e PDF](layouts.md) para o fluxo de trabalho.

## Falhas ao salvar o projeto

Salvar e Salvar Como fechar o indicador de salvamento e reativar o Perastage antes de mostrar uma caixa de diálogo de falha. O indicador pertence à janela do Perastage e não tem nenhum estilo sempre-em-topo em todo o sistema.

Duplicar os UUIDs de SceneObject importados e os campos opcionais vazios do Truss GDTF não impedem mais a economia normal do projeto ou a exportação canônica de MVR. Objetos separados, atribuições de classe e recursos de modelo compartilhado são retidos. As ligações de Truss/Support opcionais incompletas são omitidas com avisos precisos no log; o resultado da exportação de MVR também expõe os detalhes de aviso.

Nós de vídeo/projetor padrão, símbolos aninhados e crianças paramétricas são retidos durante a economia normal do projeto e a exportação de MVR; eles não precisam de um editor para sobreviver. Defeitos de origem recuperáveis são reparados ou projetados com avisos específicos de campo no log. Referências de mídia/modelo ausentes e relacionamentos inválidos podem ser omitidos enquanto outro conteúdo do projeto permanece disponível; os perfis de refletor necessários ausentes podem usar a definição genérica instalada. As divulgações de recuperação permanecem na cena salva e estão logadas em reabertura. Mantenha o pacote de origem original para restaurar ativos ausentes. Para um erro de arquivo real, verifique o destino, permissões e espaço livre. As gravações falhadas preservam o arquivo anterior e o estado da sessão não salvo. O MVR importado nunca é reescrito.

## Problemas de projeto e tempo de execução

Salve uma cópia de projeto separada quando possível, reinicie o Perastage e reabra-o. Verifique novamente dados críticos em 2D, 3D e tabelas. Para navegação 3D lenta, inferior [Detalhe do modelo](preferences.md#3d-visualizador) ou habilitar o proxy de navegação. Compare com um pequeno projeto para isolar problemas específicos da cena.

## Credenciais do GDTF Share

Os carregamentos e downloads online exigem um acesso de conta e rede; [navegação em catálogo em cache](gdtf-download.md#navegação-em-cache-e-offline) permanece disponível offline.

Se o Perastage avisar que o armazenamento de credenciais seguro em tempo de execução não está disponível, a senha é utilizável para a operação atual, mas não é retida. Verifique se a sua loja de credenciais do sistema operacional está disponível; Linux precisa de um provedor de Serviços Secretos ativo, como o GNOME Keyring ou o KWallet. Se o aviso persistir em um pacote de lançamento, inclua-o no seu relatório. Não inclua senhas.

## Registros e relatórios de diagnóstico

Use **Help → Open Logs Folder** para encontrar `perastage.log`, o lançamento anterior `perastage.previous.log`, e o `crash_reports` subpasta.

Locais de log padrão:

- Windows: `%LOCALAPPDATA%\Perastage\logs\`
- macOS: `~/Library/Logs/Perastage/`
- Linux: `${XDG_STATE_HOME}/perastage/logs/`, ou `~/.local/state/perastage/logs/` se não estiver definido.

Use **Help → Export Diagnostic Report...** para um relatório de texto com detalhes de compilação/plataforma, informações OpenGL disponíveis e linhas de log recentes. Os relatórios permanecem locais e não são carregados automaticamente. Revise o relatório antes de compartilhá-lo, juntamente com etapas de reprodução e um pequeno arquivo de exemplo quando possível.

Fonte-construção, dependência e falhas de cadeia de ferramentas pertencem ao [guia de construção de desenvolvedores](https://github.com/PeramatoG/Perastage/blob/main/docs/developer/build.md).
