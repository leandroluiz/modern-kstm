<!-- SPDX-FileCopyrightText: 2026 Modern KSTM contributors -->
<!-- SPDX-License-Identifier: GPL-3.0-or-later -->

# Changelog

Todas as mudanças notáveis deste projeto serão documentadas neste arquivo.

O formato segue [Keep a Changelog](https://keepachangelog.com/pt-BR/1.1.0/)
e o projeto adere ao [Versionamento Semântico](https://semver.org/lang/pt-BR/).

## [1.0.0] - 2026-12-26

### Adicionado

- Primeira versão estável do Modern KSTM, com suporte declarado a KDE Plasma
  6.7.5 ou superior, sem foco em uma distribuição específica.
- Modelo de perfis e túneis com validação e suporte a `-L`, `-R` e `-D`.
- Armazenamento JSON versionado (`schema v1`) com escrita atômica e permissão
  `0600`.
- Importadores para configurações legadas do KSTM e do gSTM.
- Geração segura do comando OpenSSH com keepalive, `ExitOnForwardFailure=yes`,
  timeout e suporte opcional a `ksshaskpass`.
- Supervisão de processos com máquina de estados, captura de stderr, parada
  graciosa com timeout e reconexão automática com backoff exponencial.
- Gerenciador de perfis com bloqueio de edição/remoção durante conexões ativas
  e autoconcxão de perfis marcados.
- Interface Qt 6 Widgets / KDE Frameworks 6 com lista de perfis, detalhes,
  preview do comando, tabela de túneis, log, editor de perfis/túneis, bandeja
  do sistema, notificações, instância única e CLI.
- Autostart via arquivo desktop e preferências via KConfig.
- Tradução para português do Brasil.
- Testes unitários com QTest e testes de integração com um `sshd` local
  cobrindo túneis locais, remotos e SOCKS5.
- Empacotamento RPM (spec para sistemas baseados em RPM) e bundle Flatpak.
- Metadados desktop, AppStream e ícone SVG.
- CI no GitHub Actions usando container Fedora 44 apenas como ambiente de build.
- Pipeline de segurança com CodeQL, `clang-tidy`, `cppcheck`, `flawfinder`,
  Trivy (segredos e misconfigurações no repositório), Grype (vulnerabilidades
  em dependências de runtime), Dependency Review e Dependabot.
- Release com apenas binário empacotado (`.tar.gz`), RPM e Flatpak.
- Documentação de arquitetura, segurança, contribuição e formatação REUSE.
