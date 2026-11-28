# analog

Analog modulation and demodulation, and receiver signal conditioning: putting a message
onto a carrier's angle and reading it back, and holding a stream's level and envelope where
the rest of a chain expects them. The blocks here work on a sample stream; nothing above a sample — a symbol,
a frame — is in scope.

The blocks live in `gr::blocks::analog`.
