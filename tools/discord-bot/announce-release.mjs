import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { ChannelType, Client, Events, GatewayIntentBits } from 'discord.js';

const scriptDirectory = path.dirname(fileURLToPath(import.meta.url));
const envPath = path.resolve(scriptDirectory, '../../.discord.env');

function readConfiguration() {
  if (!fs.existsSync(envPath)) throw new Error('Discord credentials file is missing.');
  const values = {};
  let bareToken;
  for (const sourceLine of fs.readFileSync(envPath, 'utf8').split(/\r?\n/)) {
    const line = sourceLine.trim();
    if (!line || line.startsWith('#')) continue;
    const match = line.match(/^([A-Za-z_][A-Za-z0-9_]*)=(.*)$/);
    if (match) values[match[1]] = match[2].trim().replace(/^['"]|['"]$/g, '');
    else if (!bareToken) bareToken = line;
  }
  return { token: values.DISCORD_BOT_TOKEN ?? bareToken, guildId: values.DISCORD_GUILD_ID };
}

const configuration = readConfiguration();
if (!configuration.token) throw new Error('Discord bot token is not configured.');

const releaseUrl = 'https://github.com/Huarch/MotionBridge/releases/tag/v0.1.6';
const digest = '6B6FBC2DCAD0256B05C38FD49B18AAFF95FA9A6C68D901CAA7257BE823F23D4D';
const announcement = `# MotionBridge v0.1.6 — Intiface Motion Output / Intiface 运动输出

- Handy now connects through Intiface Central; the separate Handy/BLE mode has been removed.
- Timed-position devices use the newest L0 target on a dedicated 20 Hz clock. Target arrival time is automatic by default (normally 50 ms), with a 50–100 ms manual option.
- Adds automatic reconnect for USB, Wi-Fi and Intiface.
- Axis controls now use 0–100%, with per-axis inversion and configurable return positions.
- Participant selection keeps the original \`participantTag\` and remains stable until the game action changes.
- Automated protocol and startup checks passed. Physical behavior can still vary by device, Intiface version, network and range settings; feedback is welcome.
- Thanks to @mooomoo and @zpoogz for testing Handy through Intiface and sharing detailed feedback.

- Handy 现统一通过 Intiface Central 连接，已移除单独的 Handy/BLE 模式。
- 定时位置设备通过独立的 20 Hz 时钟输出最新 L0 目标。目标到达时间默认自动（通常 50 ms），也可手动设置 50–100 ms。
- USB、Wi-Fi 和 Intiface 均新增自动重连。
- 轴控制统一为 0–100%，并新增每轴反转和可调归中位置。
- 参与者直接显示原始 \`participantTag\`，并稳定保持到游戏动作切换。
- 协议和启动自动检查已通过。实际表现仍会受设备、Intiface 版本、网络和行程设置影响，欢迎反馈。
- 特别感谢 @mooomoo 和 @zpoogz 参与 Handy 通过 Intiface 的实机测试并提供详细反馈。

Download / 下载：<${releaseUrl}>
SHA-256: \`${digest}\``;

const client = new Client({ intents: [GatewayIntentBits.Guilds] });

client.once(Events.ClientReady, async (readyClient) => {
  try {
    const guild = configuration.guildId
      ? await readyClient.guilds.fetch(configuration.guildId)
      : (await readyClient.guilds.fetch()).first();
    if (!guild) throw new Error('No Discord server is available to the bot.');
    await guild.channels.fetch();
    const channel = guild.channels.cache.find(
      candidate => candidate.type === ChannelType.GuildText && candidate.name === 'announcements',
    );
    if (!channel) throw new Error('The live announcements channel was not found.');

    const recent = await channel.messages.fetch({ limit: 20 });
    const duplicate = recent.find(message => message.content.includes(releaseUrl) && message.content.includes(digest));
    if (duplicate) {
      const message = await duplicate.edit(announcement);
      console.log(JSON.stringify({ status: 'updated', guild: guild.name, channel: channel.name, messageUrl: message.url }));
      return;
    }

    const message = await channel.send(announcement);
    console.log(JSON.stringify({ status: 'published', guild: guild.name, channel: channel.name, messageUrl: message.url }));
  } finally {
    readyClient.destroy();
  }
});

client.login(configuration.token).catch(error => {
  console.error(error.message);
  process.exitCode = 1;
});
