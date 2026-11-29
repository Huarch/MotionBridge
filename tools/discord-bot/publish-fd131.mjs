import crypto from 'node:crypto';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import {
  ChannelType,
  REST,
  Routes,
} from 'discord.js';

const scriptDirectory = path.dirname(fileURLToPath(import.meta.url));
const repositoryRoot = path.resolve(scriptDirectory, '../..');
const envPath = path.join(repositoryRoot, '.discord.env');
const archivePath = path.resolve(
  repositoryRoot,
  '../MotionBridge-GameMod/fallen-doll-131/dist/MotionBridge-FallenDoll-1.31-Mod-0.1.0.zip',
);
const archiveName = path.basename(archivePath);
const expectedDigest = 'A4503B0D1AADE3C77C89B440E14785FE42E3B600DD5D2C205602DD2FB83BBFC2';
const dryRun = process.argv.includes('--dry-run');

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

function sha256(filePath) {
  const hash = crypto.createHash('sha256');
  hash.update(fs.readFileSync(filePath));
  return hash.digest('hex').toUpperCase();
}

if (!fs.existsSync(archivePath)) throw new Error(`Release archive is missing: ${archivePath}`);
const archiveBytes = fs.statSync(archivePath).size;
const actualDigest = sha256(archivePath);
if (actualDigest !== expectedDigest) {
  throw new Error(`Release archive SHA-256 mismatch: ${actualDigest}`);
}

const announcement = `# Fallen Doll 1.31 Experimental Mod / 实验版 Mod

This compatibility build is being shared in response to requests from some Fallen Doll 1.31 users. Its overall motion and recognition quality is **not as good as the current Demo/Playtest Mods**, so please treat it as an experimental option rather than the recommended main version. Some scenes may be missed or feel less accurate/stable.

- One archive supports Desktop and VR through the installer menu.
- Extract the whole ZIP, close the game, run \`Install Mod.cmd\`, and choose Desktop or VR.
- Keep device output locked during the first test; confirm \`STREAM ONLINE\` and the preview first.
- Package/install checks passed, but current Desktop and VR game-runtime results still need community feedback.

这个兼容版本主要是为了回应部分 Fallen Doll 1.31 用户的请求。它的动作识别和整体效果**不如目前的 Demo/Playtest 主力 Mod**，请把它当作实验性选项，而不是推荐主版本；部分场景可能无法识别，动作准确度或稳定性也可能较低。

- 一个压缩包通过安装菜单支持 Desktop 和 VR。
- 完整解压 ZIP，关闭游戏，运行 \`Install Mod.cmd\`，再选择 Desktop 或 VR。
- 首次测试先不要解锁设备输出，只确认 \`STREAM ONLINE\` 和预览。
- 安装包与安装流程检查已通过，但当前 Desktop/VR 游戏内效果仍需要社区反馈。

File / 文件：\`${archiveName}\`
SHA-256：\`${expectedDigest}\``;

if (announcement.length > 2000) {
  throw new Error(`Announcement exceeds Discord's 2000-character limit: ${announcement.length}`);
}

const configuration = readConfiguration();
if (!configuration.token) throw new Error('Discord bot token is not configured.');

async function main() {
  // Use Discord's REST API so publishing does not depend on a long-lived
  // gateway socket. This is safer for one-shot release announcements and
  // keeps retries idempotent after transient WebSocket timeouts.
  const rest = new REST({ version: '10' }).setToken(configuration.token);
  const currentUser = await rest.get(Routes.user());
  const availableGuilds = await rest.get(Routes.userGuilds());
  const guild = configuration.guildId
    ? availableGuilds.find(candidate => candidate.id === configuration.guildId)
    : availableGuilds[0];
  if (!guild) throw new Error('The configured Discord server is not available to the bot.');

  const channels = await rest.get(Routes.guildChannels(guild.id));
  const channel = channels.find(
    candidate => candidate.type === ChannelType.GuildText && candidate.name === 'announcements',
  );
  if (!channel) throw new Error('The live announcements channel was not found.');

  const recent = await rest.get(Routes.channelMessages(channel.id), {
    query: new URLSearchParams({ limit: '50' }),
  });
  const duplicate = recent.find(message =>
    message.author.id === currentUser.id
    && message.content.includes(expectedDigest)
    && message.content.includes(archiveName));

  if (dryRun) {
    console.log(JSON.stringify({
      status: 'dry-run-ok',
      guild: guild.name,
      channel: channel.name,
      archiveName,
      archiveBytes,
      sha256: actualDigest,
      announcementCharacters: announcement.length,
      duplicate: Boolean(duplicate),
    }));
    return;
  }

  const body = { content: announcement, allowed_mentions: { parse: [] } };
  let message;
  let status;
  if (duplicate) {
    const hasArchive = duplicate.attachments.some(attachment => attachment.filename === archiveName);
    const options = { body };
    if (!hasArchive) {
      options.files = [{ data: fs.readFileSync(archivePath), name: archiveName }];
    }
    message = await rest.patch(Routes.channelMessage(channel.id, duplicate.id), options);
    status = 'updated';
  } else {
    message = await rest.post(Routes.channelMessages(channel.id), {
      body,
      files: [{ data: fs.readFileSync(archivePath), name: archiveName }],
    });
    status = 'published';
  }

  const verifiedMessage = await rest.get(Routes.channelMessage(channel.id, message.id));
  const uploadedArchive = verifiedMessage.attachments.find(
    attachment => attachment.filename === archiveName && attachment.size === archiveBytes,
  );
  if (!verifiedMessage.content.includes(expectedDigest) || !uploadedArchive) {
    throw new Error('Discord readback did not contain the expected announcement and archive attachment.');
  }

  console.log(JSON.stringify({
    status,
    guild: guild.name,
    channel: channel.name,
    messageId: verifiedMessage.id,
    messageUrl: `https://discord.com/channels/${guild.id}/${channel.id}/${verifiedMessage.id}`,
    attachmentName: uploadedArchive.filename,
    attachmentBytes: uploadedArchive.size,
    sha256: actualDigest,
  }));
}

main().catch(error => {
  console.error(error.message);
  process.exitCode = 1;
});
