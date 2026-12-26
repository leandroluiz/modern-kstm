<!-- SPDX-FileCopyrightText: 2026 KSTM Modern contributors -->
<!-- SPDX-License-Identifier: GPL-3.0-or-later -->

# Política de segurança

## Versões suportadas

| Versão | Suporte |
| ------ | ------- |
| 1.x    | Sim     |

## Modelo de segurança

- O KSTM Modern é um front-end para o cliente OpenSSH do sistema. A segurança
  da autenticação, criptografia, verificação de chave de host e encaminhamento
  de portas é responsabilidade do OpenSSH.
- O aplicativo **não armazena senhas, passphrases, chaves privadas ou tokens**.
  Ele referencia arquivos de identidade e delega prompts ao `ssh-agent` ou,
  opcionalmente, ao `ksshaskpass` via `SSH_ASKPASS`.
- O comando `ssh` é executado sem shell, com argumentos em lista. Entradas de
  perfil são validadas para impedir que valores iniciados por `-` sejam
  interpretados como opções.
- O bind padrão é `127.0.0.1`. O aplicativo nunca adiciona `-g`; abrir um
  túnel em interface pública exige escolha explícita do usuário no campo de
  endereço de escuta.
- A verificação de chave de host segue o padrão do OpenSSH. A opção
  `StrictHostKeyChecking=accept-new` é opt-in por perfil; chaves alteradas
  continuam sendo rejeitadas.
- O arquivo `~/.config/kstm-modern/profiles.json` é gravado de forma atômica
  com permissão `0600`.
- No Linux, processos `ssh` filhos recebem `PR_SET_PDEATHSIG=SIGTERM` para
  evitar túneis órfãos em caso de encerramento anormal do aplicativo.
- O sandbox Flatpak usa permissões explícitas para `~/.ssh`, configuração do
  aplicativo, autostart e socket do `ssh-agent`.

## Relatando vulnerabilidades

Não abra uma issue pública para vulnerabilidades. Envie um relato privado aos
mantenedores (por exemplo, pelo recurso de *Security Advisories* do GitHub) com:

- versão do KSTM Modern, distribuição e versão do OpenSSH;
- passos para reproduzir;
- impacto esperado;
- possível correção, se houver.

Você receberá uma confirmação em até 72 horas. Por favor, aguarde a publicação
de uma correção antes de divulgar o problema publicamente.
