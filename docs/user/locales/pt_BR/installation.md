# Instalação

Baixe o Perastage pelo [site oficial](https://perastage.luismaperamato.com/#download), que oferece downloads diretos para cada plataforma e notas de versão. Se os metadados estiverem indisponíveis, consulte a [versão mais recente no GitHub](https://github.com/PeramatoG/Perastage/releases/latest). Os pacotes disponíveis podem variar a cada versão.

## Windows

**Usuários da Microsoft Store**

Atualize o Perastage pela [Microsoft Store](https://apps.microsoft.com/detail/9NM4CFTK4H6Z). Se a versão 1.7.0 da loja oferecer uma atualização pelo GitHub, ignore o instalador independente. As etapas para Windows abaixo são para instalações diretas.

1. Baixe o instalador oficial do x64 e execute o arquivo de configuração.
2. O Windows SmartScreen pode alertar sobre um aplicativo não reconhecido. Verifique se o arquivo veio da versão oficial. Se você confia, escolha **More info → Run anyway**, quando disponível.
3. Instalação completa e lançamento Perastage a partir do atalho instalado.

Não desative o Windows Defender ou o SmartScreen.

## macOS

1. Escolha **macOS 15 — Apple Silicon (Compatibility Build)** para macOS 15 ou **macOS 26 — Apple Silicon** para macOS 26. Ambas as compilações têm como alvo ARM64; Intel Macs não são suportados por esses pacotes.
2. Abra o DMG e arraste o Perastage para Aplicações.
3. Tente lançar o Perastage.
4. As compilações atuais não são assinadas ou autenticadas pelo Developer ID pela Apple. Se o Gatekeeper bloquear o aplicativo porque o desenvolvedor não pode ser verificado e você confia no download oficial, use **System Settings → Privacy & Security → Open Anyway**, quando disponível.

Consulte [Orientação da Apple sobre abertura de aplicativos com segurança](https://support.apple.com/en-us/102445). Mantenha o Gatekeeper habilitado.

### Solução avançada de problemas do macOS

Algumas versões do macOS podem dizer que o aplicativo está danificado. Baixe-o novamente a partir do lançamento oficial primeiro. Somente depois de verificar sua fonte oficial e confiar no arquivo, os usuários avançados podem executar:

```bash
xattr -dr com.apple.quarantine /Applications/Perastage.app
```

Isso remove recursivamente a quarentena deste aplicativo e ignora a verificação do Gatekeeper baseada em quarentena. Não verifica o aplicativo ou repara a corrupção. Nunca use em um download não confiável ou remova a quarentena globalmente.

## Linux AppImage

1. Baixe o AppImage x86_64. Use um sistema x86_64 compatível com Ubuntu 22.04 ou posterior.
2. Na pasta de download, torne-o executável:

```bash
chmod +x Perastage-*.AppImage
```

3. Abra o AppImage para lançar o Perastage. O AppImage normalmente não requer instalação.

## Arch Linux (experimental)

O pacote nativo x86_64 é experimental. Na pasta que contém o pacote baixado, instale-o com:

```bash
sudo pacman -U ./Perastage-*-arch-x86_64.pkg.tar.zst
```

Em seguida, inicie o Perastage no menu de aplicativos.

## Sua biblioteca editável

Use **Tools → Open user library folder** para encontrar dicionários graváveis, perfis de refletor e outros conteúdos da biblioteca. No Windows o padrão é `%LOCALAPPDATA%\Perastage\library\`.

Mantenha o conteúdo da biblioteca personalizado apoiado. Os padrões agrupados preenchem arquivos ausentes da biblioteca de usuários sem sobrescrever seus arquivos existentes; edite a cópia do usuário em vez do diretório de instalação.

Para problemas de lançamento, importação ou falta de conteúdo, consulte [Solução de problemas](troubleshooting.md). As instruções de construção de origem pertencem ao [guia de construção de desenvolvedores](https://github.com/PeramatoG/Perastage/blob/main/docs/developer/build.md).
