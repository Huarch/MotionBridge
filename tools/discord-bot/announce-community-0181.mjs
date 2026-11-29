import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { REST, Routes, ChannelType } from 'discord.js';
import { ProxyAgent } from 'undici';

const here = path.dirname(fileURLToPath(import.meta.url));
const values = {};
let bareToken;
for (const source of fs.readFileSync(path.resolve(here, '../../.discord.env'), 'utf8').split(/\r?\n/)) {
  const line = source.trim();
  if (!line || line.startsWith('#')) continue;
  const match = line.match(/^([A-Za-z_][A-Za-z0-9_]*)=(.*)$/);
  if (match) values[match[1]] = match[2].trim().replace(/^['"]|['"]$/g, '');
  else if (!bareToken) bareToken = line;
}
const rest = new REST({ version: '10', agent: new ProxyAgent('http://127.0.0.1:7890') }).setToken(values.DISCORD_BOT_TOKEN ?? bareToken);
const guilds = await rest.get(Routes.userGuilds());
const guild = values.DISCORD_GUILD_ID ? guilds.find(g => g.id === values.DISCORD_GUILD_ID) : guilds[0];
if (!guild) throw new Error('Configured guild unavailable.');
const channels = await rest.get(Routes.guildChannels(guild.id));
const channel = channels.find(c => c.type === ChannelType.GuildText && c.name === 'announcements');
if (!channel) throw new Error('Announcements channel unavailable.');
const recent = await rest.get(Routes.channelMessages(channel.id), { query: new URLSearchParams({ limit: '15' }) });
if (!process.argv.includes('--publish')) {
  console.log(JSON.stringify({ guild: guild.name, channel: channel.name, recent: recent.slice(0, 4).map(m => ({ content: m.content, url: `https://discord.com/channels/${guild.id}/${channel.id}/${m.id}` })) }));
} else {
  const file = process.argv[process.argv.indexOf('--publish') + 1];
  const content = fs.readFileSync(file, 'utf8');
  if (content.length > 2000) throw new Error('Announcement exceeds Discord limit.');
  const releaseUrl = 'https://github.com/Huarch/MotionBridge-GameMod/releases/tag/fallen-doll-community-v0.18.1';
  if (!content.includes(releaseUrl)) throw new Error('Expected release URL missing.');
  const duplicate = recent.find(m => m.content.includes(releaseUrl) || m.content.includes("releases/tag/fallen-doll-playtest-v0.18.1"));
  if (duplicate) {
    const message = await rest.patch(Routes.channelMessage(channel.id, duplicate.id), { body: { content, allowed_mentions: { parse: [] } } });
    if (message.content !== content) throw new Error('Announcement update verification failed.');
    console.log(JSON.stringify({ status: 'updated', url: `https://discord.com/channels/${guild.id}/${channel.id}/${duplicate.id}` }));
  } else {
    const message = await rest.post(Routes.channelMessages(channel.id), { body: { content, allowed_mentions: { parse: [] } } });
    const verified = await rest.get(Routes.channelMessage(channel.id, message.id));
    if (verified.content !== content) throw new Error('Published content verification failed.');
    console.log(JSON.stringify({ status: 'published', url: `https://discord.com/channels/${guild.id}/${channel.id}/${message.id}` }));
  }
}
