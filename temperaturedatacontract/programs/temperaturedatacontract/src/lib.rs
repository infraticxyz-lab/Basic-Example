use anchor_lang::prelude::*;

declare_id!("7GgVT6MYfd1q9oBrQH9pPCoLFaBZDNX7TK1Bm74nmEd5");

#[program]
pub mod temperature_logger {
    use super::*;

    pub fn initialize(ctx: Context<Initialize>) -> Result<()> {
        let temp_data = &mut ctx.accounts.temp_data;
        temp_data.authority = *ctx.accounts.authority.key;
        temp_data.temperature = 0;
        temp_data.humidity = 0;
        Ok(())
    }

    pub fn update_temperature(ctx: Context<UpdateTemperature>, temperature: i64, humidity: i64) -> Result<()> {
        let data = &mut ctx.accounts.temp_data;
        require_keys_eq!(ctx.accounts.authority.key(), data.authority, CustomError::Unauthorized);

        data.temperature = temperature;
        data.humidity = humidity;
        Ok(())
    }
}

#[derive(Accounts)]
#[instruction()]
pub struct Initialize<'info> {
    #[account(
        init,
        payer = authority,
        space = 8 + 32 + 8 + 8, // discriminator + Pubkey + i64 (temp) + i64 (humidity)
        seeds = [b"temp_data", authority.key().as_ref()],
        bump
    )]
    pub temp_data: Account<'info, TemperatureData>,

    #[account(mut)]
    pub authority: Signer<'info>,

    pub system_program: Program<'info, System>,
}

#[derive(Accounts)]
pub struct UpdateTemperature<'info> {
    #[account(
        mut,
        seeds = [b"temp_data", authority.key().as_ref()],
        bump
    )]
    pub temp_data: Account<'info, TemperatureData>,

    #[account(mut)]
    pub authority: Signer<'info>,
}

#[account]
pub struct TemperatureData {
    pub authority: Pubkey,
    pub temperature: i64,
    pub humidity: i64,
}

#[error_code]
pub enum CustomError {
    #[msg("Only the authority can update the temperature.")]
    Unauthorized,
}