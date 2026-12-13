#ifndef OBERIN_PASSWORD_POLICY_H
#define OBERIN_PASSWORD_POLICY_H

// Shared account-password policy. Keep native character creation, splash/login,
// packet sizing, and migration tooling aligned to avoid drift between paths.
#define kOberinPasswordMinLength 5
#define kOberinPasswordMaxLength 20
#define kOberinAuthPasswordFieldBytes (kOberinPasswordMaxLength + 1)

#endif
