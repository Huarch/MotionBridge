import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import {
  ChannelType,
  Client,
  Events,
  GatewayIntentBits,
  PermissionFlagsBits,
  SlashCommandBuilder,
} from 'discord.js';

const scriptDirectory = path.dirname(fileURLToPath(import.meta.url));
const envPath = path.resolve(scriptDirectory, '../../.discord.env');

function readDiscordEnv(filePath) {
  if (!fs.existsSync(filePath)) {
    throw new Error(`Missing credentials file: ${filePath}`);
  }

  const values = {};
  let bareToken;
  for (const sourceLine of fs.readFileSync(filePath, 'utf8').split(/\r?\n/)) {
    const line = sourceLine.trim();
    if (!line || line.startsWith('#')) continue;

    const match = line.match(/^([A-Za-z_][A-Za-z0-9_]*)=(.*)$/);
    if (match) {
      values[match[1]] = match[2].trim().replace(/^['"]|['"]$/g, '');
    } else if (!bareToken) {
      // Compatibility with a file containing only the token. Keep it local and never log it.
      bareToken = line;
    }
  }

  return {
    token: values.DISCORD_BOT_TOKEN ?? bareToken,
    guildId: values.DISCORD_GUILD_ID,
    staffRoleId: values.DISCORD_STAFF_ROLE_ID,
  };
}

const configuration = readDiscordEnv(envPath);
if (!configuration.token) {
  throw new Error('Set DISCORD_BOT_TOKEN in .discord.env before starting the bot.');
}

const categories = [
  {
    name: '📌 START HERE',
    channels: [
      { name: 'welcome', topic: 'Welcome / 欢迎。Choose English or 中文, then start here.', readOnly: true },
      { name: 'rules', topic: 'Community rules / 社区规则。', readOnly: true },
      { name: 'announcements', topic: 'Official announcements / 官方公告。', readOnly: true },
      { name: 'download-and-install', topic: 'Downloads and installation guide / 下载与安装说明。', readOnly: true },
    ],
  },
  {
    name: '💬 COMMUNITY',
    channels: [
      { name: 'general-en', topic: 'General English discussion.' },
      { name: '综合讨论', topic: 'MotionBridge 中文综合讨论。' },
      { name: 'showcase', topic: 'Share MotionBridge setups and results / 分享设置与效果。' },
    ],
  },
  {
    name: '🛠 SUPPORT & FEEDBACK',
    channels: [
      {
        name: 'bug-reports',
        type: ChannelType.GuildForum,
        topic: 'Report reproducible MotionBridge issues. Use tags and include the report template.',
        tags: ['Demo', 'Playtest', 'Windows', 'Install', 'Motion Output', 'Device', 'Confirmed', 'Need Info', 'Fixed'],
      },
      {
        name: 'feature-requests',
        type: ChannelType.GuildForum,
        topic: 'Feature requests and voting / 功能建议与投票。',
        tags: ['UI', 'Game Adapter', 'Device Support', 'Documentation', 'Planned', 'Accepted', 'Declined'],
      },
      { name: 'support-and-troubleshooting', topic: 'Setup, compatibility, Intiface, hardware, and troubleshooting / 安装、兼容性、Intiface、硬件与排错。' },
    ],
  },
];

const teamCategory = {
  name: '🔒 TEAM',
  private: true,
  channels: [
    { name: 'staff-chat', topic: 'Private staff discussion.' },
    { name: 'bug-triage', topic: 'Private bug triage.' },
    { name: 'mod-log', topic: 'Private moderation log.' },
    { name: 'release-planning', topic: 'Private release planning.' },
  ],
};

const starterMessages = new Map([
  ['welcome', `# Welcome to MotionBridge / 欢迎来到 MotionBridge

**English**
MotionBridge works with the matching Fallen Doll Mod to turn live game motion into device output. Start with <#DOWNLOAD_AND_INSTALL>, use <#GENERAL_EN> for English discussion, <#SUPPORT_AND_TROUBLESHOOTING> for setup or compatibility help, and <#BUG_REPORTS> for reproducible faults.

**中文**
MotionBridge 与对应的 Fallen Doll Mod 配合，把游戏中的实时动作转换为设备输出。请先查看 <#DOWNLOAD_AND_INSTALL>；中文讨论请前往 <#综合讨论>，安装、兼容性和排错请前往 <#SUPPORT_AND_TROUBLESHOOTING>，可复现的故障请提交到 <#BUG_REPORTS>。

Please read #rules before posting. / 发言前请先阅读 #rules。`],
  ['rules', `# Community rules / 社区规则

1. Be respectful. No harassment, hate speech, threats, or personal attacks. / 请保持尊重，不进行人身攻击、骚扰或威胁。
2. Use the English or 中文 discussion area where possible. / 请尽量在对应语言分区讨论。
3. Do not share pirated game files, leaked content, accounts, or personal information. / 禁止分享盗版游戏文件、泄露内容、账号或个人信息。
4. Keep technical reports factual and reproducible. / 技术反馈请尽量提供可复现信息。
5. Test the 3D preview before arming device output; use conservative ranges when trying a new scene or device. / 新场景或新设备请先检查 3D 预览，并使用保守的输出范围。
6. Staff may move, tag, lock, or remove posts to keep support searchable. / 管理员可移动、标记、锁定或移除内容以保持支持区可检索。`],
  ['announcements', `# Official announcements / 官方公告

**English**
This read-only channel contains MotionBridge releases, compatibility notices, and project news. Current downloads: <https://github.com/Huarch/MotionBridge/releases/latest> and <https://github.com/Huarch/MotionBridge-GameMod/releases>. Choose the Mod package that matches your Demo or Playtest installation.

**中文**
本只读频道用于发布 MotionBridge 版本、兼容性说明和项目公告。当前下载地址：<https://github.com/Huarch/MotionBridge/releases/latest> 与 <https://github.com/Huarch/MotionBridge-GameMod/releases>。请按实际 Demo 或 Playtest 安装选择对应的 Mod 发布包。`],
  ['release-notes', `# Releases / 版本更新

Always download the current packaged release, not a source archive:

- MotionBridge (Windows x64 portable): <https://github.com/Huarch/MotionBridge/releases/latest>
- Fallen Doll Mod (choose the newest matching **Demo** or **Playtest** package): <https://github.com/Huarch/MotionBridge-GameMod/releases>

Each Release page provides its own SHA-256. Verify the checksum for the package you actually downloaded.`],
  ['download-and-install', `# Install MotionBridge + Fallen Doll Mod / 安装说明

**English**
1. Download the newest Fallen Doll Mod **Release** that matches Demo or Playtest, then close the game.
2. Run \`Install-Mod.ps1\` and select the game folder, or copy the package's \`Game\` contents to \`Paralogue/Binaries/Win64\`.
3. Extract the latest MotionBridge portable ZIP and start \`MotionBridge.exe\`.
4. Enter an HAnime and wait for **STREAM ONLINE**.
5. Check the 3D preview before connecting hardware.
6. Select USB, Wi-Fi, or Intiface; verify the port/address and conservative ranges, then explicitly select **ARM OUTPUT**.

**中文**
1. 按实际 Demo 或 Playtest 下载最新的 Fallen Doll Mod **Release**，然后关闭游戏。
2. 运行 \`Install-Mod.ps1\` 并选择游戏目录，或将包内 \`Game\` 的内容复制到 \`Paralogue/Binaries/Win64\`。
3. 解压最新版 MotionBridge 便携包并启动 \`MotionBridge.exe\`。
4. 进入 HAnime，等待 **STREAM ONLINE**。
5. 连接硬件前先检查 3D 预览。
6. 选择 USB、Wi-Fi 或 Intiface；确认端口/地址和保守的输出范围后，再手动选择 **ARM OUTPUT**。

Stop/disarm before changing hardware or testing a new pose. / 更换硬件或测试新姿势前，请先停止/解除输出。`],
  ['known-issues', `# Current limitations / 当前限制

- Demo and Playtest use different Mod packages. Do not mix editions.
- Intiface currently uses the first declared **Linear** feature and maps it from \`L0\`; it is not a generic SR6 mapping.
- Device output starts disarmed by design. A visible preview or an online stream is not permission to arm output before you verify the motion.
- The project is unofficial and does not include game assets, device drivers, or Intiface Desktop.

For a new issue, create a post in #bug-reports and include the requested environment details.`],
  ['support-and-troubleshooting', `# Support and troubleshooting / 支持与排错

**English**
- **STREAM WAITING is not a network error.** The Mod writes \`%USERPROFILE%/.f8/studio/games/fallen-doll/runtime/fd-skeleton.ndjson\`; MotionBridge reads that same file.
- Use the Mod Release matching your exact Demo or Playtest installation. Verify \`dwmapi.dll\`, \`ue4ss/UE4SS.dll\`, and \`ue4ss/Mods/fd_tcode_probe/Scripts/main.lua\` exist under \`Paralogue/Binaries/Win64\`.
- Enter a recognised HAnime and check that the motion file keeps updating. Read \`ue4ss/UE4SS.log\` to distinguish UE4SS injection from Lua Mod loading. Old \`F8STUDIO_GAMES_DIR\` or \`FD_TCODE_RUNTIME_DIR\` variables can redirect the folder.
- For unexpected movement, disarm output and verify the 3D preview. For USB/Wi-Fi, confirm the port or address; Wi-Fi defaults to \`tcode.local:8000\`.
- For Intiface, confirm Intiface Desktop and a Linear feature. Current support maps \`L0\` to the first declared Linear feature; it is not a generic SR6 mapping.

**中文**
- **STREAM WAITING 不是网络连接错误。** Mod 会写入 \`%USERPROFILE%/.f8/studio/games/fallen-doll/runtime/fd-skeleton.ndjson\`，MotionBridge 读取同一个文件。
- 请按实际 Demo 或 Playtest 安装选择 Mod 发布包，并确认 \`Paralogue/Binaries/Win64\` 下有 \`dwmapi.dll\`、\`ue4ss/UE4SS.dll\` 和 \`ue4ss/Mods/fd_tcode_probe/Scripts/main.lua\`。
- 进入已识别的 HAnime，确认动作文件持续更新。通过 \`ue4ss/UE4SS.log\` 区分 UE4SS 未注入和 Lua Mod 未加载；旧的 \`F8STUDIO_GAMES_DIR\` 或 \`FD_TCODE_RUNTIME_DIR\` 变量可能会改写运行目录。
- 动作异常时先解除输出并检查 3D 预览；USB/Wi-Fi 请确认端口或地址，Wi-Fi 默认 \`tcode.local:8000\`。
- Intiface 请确认 Intiface Desktop 正在运行且设备有 Linear 功能。当前仅将 \`L0\` 映射到第一个声明的 Linear 功能，并非通用 SR6 映射。

仍无法解决？请在 #bug-reports 提供 MotionBridge 版本、游戏版本、完整下载 ZIP 文件名、场景/动作、输出方式、UE4SS.log 相关内容，以及动作文件是否存在并持续更新。`],
  ['hardware-and-devices', `# Hardware and device support / 硬件与设备

Supported output methods are USB TCode, Wi-Fi UDP TCode (default \`tcode.local:8000\`), and Intiface Desktop. MotionBridge provides six real-time axes for SR6 and uses \`L0\` for OSR2.

Before arming any device, verify the live 3D preview and set safe, conservative ranges. For Intiface reports, include the Intiface version and the device's advertised features.`],
  ['demo-mod-support', `# Fallen Doll Demo Mod / Demo Mod 支持

Use the newest release package labelled **Demo** from <https://github.com/Huarch/MotionBridge-GameMod/releases>. Do not install a Playtest package into a Demo game folder.

Install the matching Mod before starting MotionBridge. Enter an HAnime and confirm **STREAM ONLINE**, then verify the 3D preview before you arm any output.

中文：这里只处理 Fallen Doll Demo 对应 Mod 的安装、兼容性和动作流问题。提问请附上 Demo 具体版本、场景/动作、MotionBridge 版本与日志或截图。`],
  ['playtest-mod-support', `# Fallen Doll Playtest Mod / Playtest Mod 支持

Use the newest release package labelled **Playtest** from <https://github.com/Huarch/MotionBridge-GameMod/releases>. Do not install a Demo package into a Playtest game folder.

Install the matching Mod before starting MotionBridge. Enter an HAnime and confirm **STREAM ONLINE**, then verify the 3D preview before you arm any output.

中文：这里只处理 Fallen Doll Playtest 对应 Mod 的安装、兼容性和动作流问题。提问请附上 Playtest 具体版本、场景/动作、MotionBridge 版本与日志或截图。`],
  ['intiface-setup', `# Intiface Desktop setup / Intiface 设置

MotionBridge supports Intiface Desktop output and is compatible with Intiface Central 2.6. Start Intiface Desktop, connect your device, then choose Intiface in MotionBridge.

Current limitation: MotionBridge uses the first device-declared **Linear** feature and maps it from L0. This is not a generic SR6 mapping. Check the 3D preview and use conservative output ranges before arming.

中文：请先启动 Intiface Desktop 并确认设备已连接，再在 MotionBridge 中选择 Intiface。反馈问题时请附 Intiface 版本、设备名称及其功能列表。`],
  ['release-discussion', `# Release discussion / 发布讨论

For current downloads, use packaged releases only:

- MotionBridge: <https://github.com/Huarch/MotionBridge/releases/latest>
- Fallen Doll Mod: <https://github.com/Huarch/MotionBridge-GameMod/releases>

Choose the newest Mod package that explicitly matches your game edition. Use #bug-reports for reproducible faults; use this channel for release, compatibility, and installation-discussion questions.

中文：请始终下载 Release 发布包，而不是源码压缩包；按 Demo 或 Playtest 选择对应 Mod。可复现故障请提交到 #bug-reports。`],
]);

const forumStarterPosts = new Map([
  ['bug-reports', {
    name: 'Read before reporting / 提交 Bug 前必读',
    content: `# Bug report template / Bug 反馈模板

Please create one post per issue and add the closest tags.

**English**
\`\`\`
MotionBridge version:
Game edition: Demo / Playtest
Game version:
Scene / action:
Output method: USB / Wi-Fi / Intiface
Expected result:
Actual result:
Steps to reproduce:
Logs / screenshots:
\`\`\`

**中文**
\`\`\`
MotionBridge 版本：
游戏版本：Demo / Playtest
游戏具体版本：
场景 / 动作：
输出方式：USB / Wi-Fi / Intiface
预期结果：
实际结果：
复现步骤：
日志 / 截图：
\`\`\`

Please disarm output before testing unexpected movement. Do not attach game assets, account details, or private information.`,
  }],
  ['feature-requests', {
    name: 'Feature request guide / 功能建议说明',
    content: `# Suggesting an improvement / 提交功能建议

Create one post for one idea. Explain the problem first, then the proposed solution and who it helps.

**English:** What problem are you solving? What would the feature do? Which game edition/device/workflow is affected?

**中文：** 你要解决什么问题？希望如何改进？它影响哪个游戏版本、设备或使用流程？

Use tags to help triage. A reaction is useful feedback, but it is not a release promise.`,
  }],
]);

function everyoneOverwrite(guild, allow = [], deny = []) {
  return { id: guild.roles.everyone.id, type: 0, allow, deny };
}

async function getOrCreateCategory(guild, definition, botUserId) {
  const existing = guild.channels.cache.find(
    (channel) => channel.type === ChannelType.GuildCategory && channel.name === definition.name,
  );
  if (existing) return { category: existing, created: false };

  const permissionOverwrites = definition.private
    ? [
        everyoneOverwrite(guild, [], [PermissionFlagsBits.ViewChannel]),
        { id: botUserId, type: 1, allow: [PermissionFlagsBits.ViewChannel] },
        ...(configuration.staffRoleId
          ? [{ id: configuration.staffRoleId, type: 0, allow: [PermissionFlagsBits.ViewChannel] }]
          : []),
      ]
    : [];

  const category = await guild.channels.create({
    name: definition.name,
    type: ChannelType.GuildCategory,
    permissionOverwrites,
    reason: 'MotionBridge community server setup',
  });
  return { category, created: true };
}

async function getOrCreateChannel(guild, parent, definition) {
  const existing = guild.channels.cache.find(
    (channel) => channel.parentId === parent.id && channel.name === definition.name,
  );
  if (existing) return { channel: existing, created: false };

  const isForum = definition.type === ChannelType.GuildForum;
  const channel = await guild.channels.create({
    name: definition.name,
    type: definition.type ?? ChannelType.GuildText,
    parent: parent.id,
    topic: definition.topic,
    availableTags: isForum ? definition.tags.map((name) => ({ name, moderated: false })) : undefined,
    permissionOverwrites: definition.readOnly
      ? [everyoneOverwrite(guild, [], [PermissionFlagsBits.SendMessages])]
      : undefined,
    reason: 'MotionBridge community server setup',
  });
  return { channel, created: true };
}

function replaceChannelReferences(content, guild) {
  const referenceMap = new Map([
    ['GENERAL_EN', 'general-en'],
    ['综合讨论', '综合讨论'],
    ['DOWNLOAD_AND_INSTALL', 'download-and-install'],
    ['SUPPORT_AND_TROUBLESHOOTING', 'support-and-troubleshooting'],
    ['BUG_REPORTS', 'bug-reports'],
  ]);

  return content.replace(/<#([^>]+)>/g, (placeholder, key) => {
    const channelName = referenceMap.get(key);
    const channel = channelName && guild.channels.cache.find((candidate) => candidate.name === channelName);
    return channel ? `<#${channel.id}>` : `#${channelName ?? key}`;
  });
}

async function ensureBotCanPost(channel, botUserId) {
  await channel.permissionOverwrites.edit(botUserId, {
    ViewChannel: true,
    SendMessages: true,
    ReadMessageHistory: true,
    CreatePublicThreads: true,
  }, 'Allow MotionBridge bot to publish starter content');
}

async function seedTextChannel(channel, content, botUserId, guild) {
  await ensureBotCanPost(channel, botUserId);
  const messages = await channel.messages.fetch({ limit: 1 });
  if (messages.size > 0) return false;
  await channel.send(replaceChannelReferences(content, guild));
  return true;
}

async function seedForumChannel(channel, post, botUserId) {
  await ensureBotCanPost(channel, botUserId);
  const active = await channel.threads.fetchActive();
  if (active.threads.size > 0) return false;
  await channel.threads.create({
    name: post.name,
    message: { content: post.content },
    reason: 'MotionBridge community starter content',
  });
  return true;
}

async function seedServerContent(guild, botUserId) {
  await guild.channels.fetch();
  const published = [];

  for (const [channelName, content] of starterMessages) {
    const channel = guild.channels.cache.find((candidate) => candidate.name === channelName && candidate.type === ChannelType.GuildText);
    if (channel && await seedTextChannel(channel, content, botUserId, guild)) {
      published.push(`#${channelName}`);
    }
  }

  for (const [channelName, post] of forumStarterPosts) {
    const channel = guild.channels.cache.find((candidate) => candidate.name === channelName && candidate.type === ChannelType.GuildForum);
    if (channel && await seedForumChannel(channel, post, botUserId)) {
      published.push(`#${channelName} starter post`);
    }
  }

  return published;
}

async function createServerStructure(guild, botUserId) {
  await guild.channels.fetch();
  const created = [];
  const existing = [];

  for (const definition of [...categories, teamCategory]) {
    const { category, created: categoryCreated } = await getOrCreateCategory(guild, definition, botUserId);
    (categoryCreated ? created : existing).push(definition.name);

    for (const channelDefinition of definition.channels) {
      const { created: channelCreated } = await getOrCreateChannel(guild, category, channelDefinition);
      (channelCreated ? created : existing).push(`#${channelDefinition.name}`);
    }
  }

  return { created, existing };
}

const commands = [
  new SlashCommandBuilder()
    .setName('setup-motionbridge-server')
    .setDescription('Create the standard MotionBridge community channel structure.')
    .setDefaultMemberPermissions(PermissionFlagsBits.ManageGuild),
  new SlashCommandBuilder()
    .setName('motionbridge-setup-status')
    .setDescription('Show whether this server is ready for MotionBridge setup.')
    .setDefaultMemberPermissions(PermissionFlagsBits.ManageGuild),
  new SlashCommandBuilder()
    .setName('seed-motionbridge-content')
    .setDescription('Publish the standard MotionBridge starter content into empty channels.')
    .setDefaultMemberPermissions(PermissionFlagsBits.ManageGuild),
].map((command) => command.toJSON());

const client = new Client({ intents: [GatewayIntentBits.Guilds] });

client.once(Events.ClientReady, async (readyClient) => {
  console.log(`MotionBridge Discord bot is online as ${readyClient.user.tag}.`);
  if (configuration.guildId) {
    const guild = await readyClient.guilds.fetch(configuration.guildId);
    await guild.commands.set(commands);
    console.log('Commands were registered in the configured server.');
    const botMember = await guild.members.fetchMe();
    if (botMember.permissions.has(PermissionFlagsBits.ManageChannels)) {
      const structure = await createServerStructure(guild, readyClient.user.id);
      const content = await seedServerContent(guild, readyClient.user.id);
      console.log(`Server structure created: ${structure.created.length} item(s). Starter content published to ${content.length} channel(s).`);
    } else {
      console.warn('Server setup was skipped because Manage Channels is missing.');
    }
  } else {
    await readyClient.application.commands.set(commands);
    console.log('Commands were registered globally. They can take up to an hour to appear.');
  }
});

client.on(Events.InteractionCreate, async (interaction) => {
  if (!interaction.isChatInputCommand() || !interaction.guild) return;

  try {
    if (interaction.commandName === 'motionbridge-setup-status') {
      await interaction.reply({
        ephemeral: true,
        content: configuration.staffRoleId
          ? 'Ready. The TEAM category will be visible to the configured staff role.'
          : 'Ready. TEAM will be private to the server owner until DISCORD_STAFF_ROLE_ID is configured.',
      });
      return;
    }

    if (interaction.commandName === 'setup-motionbridge-server' || interaction.commandName === 'seed-motionbridge-content') {
      const botMember = await interaction.guild.members.fetchMe();
      if (!botMember.permissions.has(PermissionFlagsBits.ManageChannels)) {
        await interaction.reply({
          ephemeral: true,
          content: 'I need the Manage Channels permission before I can create the MotionBridge server structure.',
        });
        return;
      }

      await interaction.deferReply({ ephemeral: true });
      if (interaction.commandName === 'setup-motionbridge-server') {
        const structure = await createServerStructure(interaction.guild, interaction.client.user.id);
        const content = await seedServerContent(interaction.guild, interaction.client.user.id);
        const created = structure.created.length ? structure.created.join(', ') : 'nothing (already complete)';
        const seeded = content.length ? content.join(', ') : 'nothing (channels already had content)';
        await interaction.editReply(`Setup complete. Created: ${created}. Starter content: ${seeded}.`);
      } else {
        const content = await seedServerContent(interaction.guild, interaction.client.user.id);
        const seeded = content.length ? content.join(', ') : 'nothing (channels already had content)';
        await interaction.editReply(`Starter content complete: ${seeded}.`);
      }
    }
  } catch (error) {
    console.error('Discord setup failed:', error);
    const message = 'Setup could not finish. Check that the bot has Manage Channels and that any configured staff role belongs to this server.';
    if (interaction.deferred || interaction.replied) {
      await interaction.editReply(message);
    } else {
      await interaction.reply({ ephemeral: true, content: message });
    }
  }
});

client.login(configuration.token);
