import {MutableRefObject, useRef} from 'react';

export function Ref<T>({
  render,
}: {
  render: (ref: MutableRefObject<T | null>) => any;
}) {
  const ref = useRef<T | null>(null);
  return render(ref);
}
