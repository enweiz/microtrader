alter table instrument add column excluded_from_forward_calc NUMERIC DEFAULT 0;
alter table instrument add column excluded_from_volatility_fit NUMERIC DEFAULT 0;