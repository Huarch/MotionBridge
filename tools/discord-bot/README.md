# MotionBridge Discord setup bot

This bot creates the bilingual MotionBridge community structure when a server manager runs `/setup-motionbridge-server`.
It is safe to run again: existing categories and channels with the same name are kept unchanged, and only missing items are created.

## 1. Configure credentials

Keep the token in the repository-root `.discord.env` file. This file is ignored by Git. The recommended format is:

```env
DISCORD_BOT_TOKEN=your-bot-token
DISCORD_GUILD_ID=your-discord-server-id
DISCORD_STAFF_ROLE_ID=optional-staff-role-id
```

`DISCORD_GUILD_ID` is strongly recommended. It makes the slash commands appear in your server immediately. To copy a server or role ID, enable **Developer Mode** in Discord's Advanced settings, then right-click the server or role and choose **Copy ID**.

A file containing only the bot token is also accepted for the initial setup, but changing it to the format above is safer and clearer.

## 2. Invite the bot

In Discord Developer Portal, open **OAuth2 → URL Generator** and select:

- Scopes: `bot`, `applications.commands`
- Bot permissions: `View Channels`, `Send Messages`, `Read Message History`, `Manage Channels`, `Manage Threads`, `Create Public Threads`

Do not grant Administrator. The bot does not need moderation, kick, ban, or role-management permissions for this setup.

## 3. Install and start

From this folder:

```powershell
npm install
npm start
```

When it says that the bot is online, it fills empty standard channels with bilingual starter content based on the MotionBridge release post. It never overwrites a channel that already has a message.

Open your Discord server and run `/setup-motionbridge-server` to create any missing channels and seed their starter content. Use `/seed-motionbridge-content` later to retry content publishing without creating channels.

The command is restricted to members with the server's **Manage Server** permission. The bot verifies that it has **Manage Channels** before changing anything.

## Created structure

- Public bilingual start, announcement, release, and install channels
- Separate English and Chinese community channels
- `bug-reports` and `feature-requests` forum channels, with triage tags
- Read-only `announcements`, `release-notes`, and `known-issues`
- A hidden TEAM category, visible to the configured staff role (or only the owner until a staff role is configured)
- Bilingual welcome, rules, downloads, install, troubleshooting, hardware, and known-limitations posts
- Bug-report and feature-request guide posts in their forum channels
- One bilingual support-and-troubleshooting channel for game edition, installation, Intiface, hardware, and diagnostics

The bot never deletes, renames, or changes existing channels.
