import * as Dialog from '@radix-ui/react-dialog'
import { X } from 'lucide-react'
import { cva } from 'class-variance-authority'
import type { ComponentProps, ReactNode } from 'react'
const style = cva('btn inline-flex items-center justify-center gap-2 transition-colors', {
  variants: { kind: { primary: 'primary', plain: 'plain', icon: 'iconbtn', subtle: 'subtle' } },
  defaultVariants: { kind: 'plain' },
})
export function Button({
  kind,
  className,
  ...props
}: ComponentProps<'button'> & { kind?: 'primary' | 'plain' | 'icon' | 'subtle' }) {
  return <button className={style({ kind, className })} {...props} />
}
export function Modal({
  title,
  close,
  children,
  wide = false,
}: {
  title: string
  close: () => void
  children: ReactNode
  wide?: boolean
}) {
  return (
    <Dialog.Root open onOpenChange={(o) => !o && close()}>
      <Dialog.Portal>
        <Dialog.Overlay className="shade" />
        <Dialog.Content className={'modal ' + (wide ? 'wide' : '')} aria-describedby={undefined}>
          <div className="between mb-5">
            <Dialog.Title>{title}</Dialog.Title>
            <Dialog.Close asChild>
              <Button kind="icon" aria-label="Close">
                <X />
              </Button>
            </Dialog.Close>
          </div>
          {children}
        </Dialog.Content>
      </Dialog.Portal>
    </Dialog.Root>
  )
}
