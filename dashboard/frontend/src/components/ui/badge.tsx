import * as React from "react";
import { cva, type VariantProps } from "class-variance-authority";
import { cn } from "../../lib/utils";

const badgeVariants = cva(
  "inline-flex items-center rounded border px-2 py-0.5 font-mono text-[11px] font-semibold uppercase tracking-wide",
  {
    variants: {
      variant: {
        healthy: "border-emerald-500/40 bg-emerald-500/15 text-emerald-300",
        degraded: "border-amber-500/40 bg-amber-500/15 text-amber-300",
        fault: "border-rose-500/40 bg-rose-500/15 text-rose-300",
        recovery: "border-sky-500/40 bg-sky-500/15 text-sky-300",
        isolated: "border-purple-500/50 bg-purple-500/20 text-purple-300",
        neutral: "border-slate-700 bg-slate-800/70 text-slate-300",
      },
    },
    defaultVariants: {
      variant: "neutral",
    },
  },
);

export interface BadgeProps
  extends React.HTMLAttributes<HTMLSpanElement>,
    VariantProps<typeof badgeVariants> {}

export function Badge({ className, variant, ...props }: BadgeProps) {
  return <span className={cn(badgeVariants({ variant }), className)} {...props} />;
}
